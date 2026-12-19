#include "features/scenery.hpp"

#include "core/player_session.hpp"
#include "core/session_registry.hpp"
#include "domain/character.hpp"
#include "domain/theme.hpp"
#include "features/player_tasks.hpp"
#include "infrastructure/scenery_gateway.hpp"

namespace rp::features {

Scenery::Scenery(PlayerTasks& tasks, rp::infrastructure::SceneryGateway& gateway, IPickupsComponent*& pickups)
    : tasks_(tasks), gateway_(gateway), pickups_(pickups) {}

void Scenery::attach() {
    tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
}

void Scenery::detach() {
    tasks_.core.getPlayers().getPlayerTextDispatcher().removeEventHandler(this);
}

void Scenery::onTick(TimePoint now) {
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

bool Scenery::onPlayerCommandText(IPlayer& player, StringView message) {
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

void Scenery::apply(rp::domain::Scenery scenery) {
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

void Scenery::clear(IPlayer& player) {
    const auto view = views_.find(player.getID());
    if (view == views_.end()) return;
    if (auto* objects = queryExtension<IPlayerObjectData>(player)) {
        for (const auto& [index, id] : view->second.objects.handles) objects->release(id);
    }
    if (auto* labels = queryExtension<IPlayerTextLabelData>(player)) {
        for (const auto& [index, id] : view->second.labels.handles) labels->release(id);
    }
}

void Scenery::stream(IPlayer& player) {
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

}  // namespace rp::features
