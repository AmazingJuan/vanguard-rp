#pragma once

#include <sdk.hpp>

#include <Server/Components/Objects/objects.hpp>
#include <Server/Components/Pickups/pickups.hpp>
#include <Server/Components/TextLabels/textlabels.hpp>

#include <chrono>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "domain/scenery.hpp"
#include "domain/text_encoding.hpp"
#include "features/feature.hpp"
#include "features/player_tasks.hpp"
#include "infrastructure/scenery_gateway.hpp"

namespace rp::features {

/// The mapping of the map files. Objects and texts exist only for whoever is near,
/// because the client can hold few of them; pickups are streamed by open.mp itself.
class Scenery final : public Feature, public PlayerTextEventHandler {
public:
    Scenery(PlayerTasks& tasks, rp::infrastructure::SceneryGateway& gateway, IPickupsComponent*& pickups)
        : tasks_(tasks), gateway_(gateway), pickups_(pickups) {}

    void attach() override {
        tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
    }

    void detach() override {
        tasks_.core.getPlayers().getPlayerTextDispatcher().removeEventHandler(this);
    }

    /// Loads at startup and retries until the backend answers; then follows people.
    void onTick(TimePoint now) override {
        if (!loaded_ && now >= nextLoad_) {
            nextLoad_ = now + std::chrono::seconds(40);  // longer than a call can take
            tasks_.io.dispatch([this] { return gateway_.load(); },
                               [this](rp::domain::Scenery scenery) {
                                   if (!loaded_) apply(std::move(scenery));
                               });
        }
        if (!loaded_ || now < nextPass_) return;
        nextPass_ = now + std::chrono::milliseconds(250);
        for (IPlayer* player : tasks_.core.getPlayers().players()) {
            if (tasks_.inWorld(player->getID())) stream(*player);
        }
    }

    // A new connection starts with nothing: what the previous one had is gone.
    void onJoin(IPlayer& player) override { views_.erase(player.getID()); }
    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override { views_.erase(player.getID()); }

    bool onPlayerCommandText(IPlayer& player, StringView message) override {
        if (std::string_view(message.data(), message.size()) != "/mapas") return false;
        const auto ticket = tasks_.inWorld(player.getID());
        if (!ticket) return true;
        const auto* session = tasks_.sessions.find(*ticket);
        tasks_.run(*ticket,
            [this, who = rp::domain::Credentials{session->accountId(), session->sessionToken()},
             character = session->characterId()] { return gateway_.reload(who, character); },
            [this](IPlayer& p, rp::core::SessionTicket, rp::infrastructure::SceneryReload result) {
                if (!result.scenery) {
                    PlayerTasks::fail(p, result.message + ".");
                    return;
                }
                apply(std::move(*result.scenery));
                PlayerTasks::say(p, result.message + ".", rp::domain::theme::kGold);
                for (const auto& warning : result.warnings) PlayerTasks::fail(p, warning);
            });
        return true;
    }

private:
    /// Below what the client can hold (1000 objects, 1024 texts), leaving room for the rest.
    static constexpr std::size_t kMaxObjects = 900;
    static constexpr std::size_t kMaxLabels = 500;
    static constexpr std::size_t kPerPass = 100;

    /// What one player has: index in the scenery -> id given by open.mp.
    struct Shown {
        std::unordered_set<int> ids;
        std::unordered_map<int, int> handles;
    };
    struct View {
        Shown objects;
        Shown labels;
    };

    /// Replaces the whole scenery.
    void apply(rp::domain::Scenery scenery) {
        for (IPlayer* player : tasks_.core.getPlayers().players()) clear(*player);
        views_.clear();
        for (int id : pickupIds_) {
            if (pickups_) pickups_->release(id);
        }
        pickupIds_.clear();

        scenery_ = std::move(scenery);
        std::vector<rp::domain::Anchor> objects, labels;
        for (const auto& o : scenery_.objects) {
            objects.push_back({o.position, o.interior, o.virtualWorld, o.streamDistance});
        }
        for (const auto& l : scenery_.labels) {
            labels.push_back({l.position, l.interior, l.virtualWorld, l.drawDistance});
        }
        objectIndex_ = rp::domain::SceneryIndex(std::move(objects));
        labelIndex_ = rp::domain::SceneryIndex(std::move(labels));

        for (const auto& p : scenery_.pickups) {
            if (!pickups_) break;
            // Not "static": open.mp never releases static pickups.
            if (IPickup* pickup = pickups_->create(p.model, static_cast<PickupType>(p.type),
                                                   {p.position.x, p.position.y, p.position.z},
                                                   static_cast<uint32_t>(p.virtualWorld), false)) {
                pickupIds_.push_back(pickup->getID());
            }
        }
        loaded_ = true;
        tasks_.core.printLn("[rp] scenery: %zu objects, %zu labels, %zu of %zu pickups",
                            scenery_.objects.size(), scenery_.labels.size(), pickupIds_.size(),
                            scenery_.pickups.size());
    }

    void clear(IPlayer& player) {
        const auto view = views_.find(player.getID());
        if (view == views_.end()) return;
        if (auto* objects = queryExtension<IPlayerObjectData>(player)) {
            for (const auto& [index, id] : view->second.objects.handles) objects->release(id);
        }
        if (auto* labels = queryExtension<IPlayerTextLabelData>(player)) {
            for (const auto& [index, id] : view->second.labels.handles) labels->release(id);
        }
    }

    void stream(IPlayer& player) {
        const Vector3 position = player.getPosition();
        const rp::domain::Viewer viewer{{position.x, position.y, position.z},
                                        static_cast<int>(player.getInterior()),
                                        player.getVirtualWorld()};
        View& view = views_[player.getID()];

        if (auto* pool = queryExtension<IPlayerObjectData>(player)) {
            update(view.objects, objectIndex_, viewer, kMaxObjects, *pool, [&](int index) {
                const auto& o = scenery_.objects[index];
                IPlayerObject* made = pool->create(o.model, {o.position.x, o.position.y, o.position.z},
                                                   {o.rotation.x, o.rotation.y, o.rotation.z},
                                                   o.drawDistance);
                return made ? made->getID() : -1;
            });
        }
        if (auto* pool = queryExtension<IPlayerTextLabelData>(player)) {
            update(view.labels, labelIndex_, viewer, kMaxLabels, *pool, [&](int index) {
                const auto& l = scenery_.labels[index];
                const auto text = rp::domain::utf8ToClient(l.text);
                IPlayerTextLabel* made = pool->create(
                    StringView(text.data(), text.size()), Colour::FromRGBA(l.colour),
                    {l.position.x, l.position.y, l.position.z}, l.drawDistance, l.testLos);
                return made ? made->getID() : -1;
            });
        }
    }

    template <typename Pool, typename Create>
    static void update(Shown& shown, const rp::domain::SceneryIndex& index, const rp::domain::Viewer& viewer,
                       std::size_t limit, Pool& pool, Create create) {
        const auto changes = rp::domain::sceneryChanges(index, viewer, shown.ids, limit, kPerPass);
        for (int i : changes.hide) {
            pool.release(shown.handles[i]);
            shown.handles.erase(i);
            shown.ids.erase(i);
        }
        for (int i : changes.show) {
            const int handle = create(i);
            if (handle < 0) break;  // the pool is full: try again on the next pass
            shown.handles.emplace(i, handle);
            shown.ids.insert(i);
        }
    }

    PlayerTasks& tasks_;
    rp::infrastructure::SceneryGateway& gateway_;
    IPickupsComponent*& pickups_;
    rp::domain::Scenery scenery_;
    rp::domain::SceneryIndex objectIndex_;
    rp::domain::SceneryIndex labelIndex_;
    std::unordered_map<int, View> views_;
    std::vector<int> pickupIds_;
    bool loaded_ = false;
    TimePoint nextLoad_{};
    TimePoint nextPass_{};
};

}  // namespace rp::features
