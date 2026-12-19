#pragma once

#include <sdk.hpp>

#include <Server/Components/Objects/objects.hpp>

#include <chrono>
#include <optional>
#include <random>
#include <string>
#include <unordered_map>

#include "domain/fishing.hpp"
#include "domain/places.hpp"
#include "domain/skill.hpp"
#include "features/feature.hpp"
#include "features/gps.hpp"
#include "features/hud.hpp"
#include "features/interaction.hpp"
#include "features/panels.hpp"
#include "features/progress.hpp"
#include "features/roleplay_chat.hpp"
#include "features/proximity.hpp"
#include "features/skill_bar.hpp"
#include "infrastructure/job_gateway.hpp"

namespace rp::features {

/// Fishing at the pier: rod in hand, wait, the backend says what bit, fight it on the skill bar,
/// land it. Whatever ends it (death, leaving, a vehicle, a window, the pier, a failed call) goes
/// through `stop`, which puts the player back as they were and resolves the hook.
class Fishing final : public Feature, public PlayerChangeEventHandler,
                public PlayerDamageEventHandler, public PlayerTextEventHandler {
public:
    Fishing(PlayerTasks& tasks, rp::infrastructure::JobGateway& jobs, Interaction& interaction, Hud& hud, Gps& gps,
            SkillBar& bar, Panels& panels, RoleplayChat& chat)
        : tasks_(tasks), jobs_(jobs), interaction_(interaction), hud_(hud), gps_(gps), bar_(bar), panels_(panels),
          chat_(chat) {}

    /// Whether the line is in the water (the fight, the wait): nothing else should start meanwhile.
    bool busy(IPlayer& player) const { return trips_.count(player.getID()) > 0; }

    void attach() override {
        tasks_.core.getPlayers().getPlayerChangeDispatcher().addEventHandler(this);
        tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
        tasks_.core.getPlayers().getPlayerDamageDispatcher().addEventHandler(this);
        interaction_.add([this](IPlayer& player, rp::core::SessionTicket, std::vector<Option>& options) {
            if (trips_.count(player.getID())) {
                options.push_back({"Recoger el sedal", [this](IPlayer& p, rp::core::SessionTicket) {
                                       stop(p, "Recoges el sedal.");
                                   }, rp::domain::Role::Primary, rp::domain::priority::kOngoing, 0.0f});
            } else if (atPier(player)) {
                options.push_back({"Pescar", [this](IPlayer& p, rp::core::SessionTicket t) { cast(p, t); },
                                   rp::domain::Role::Primary, rp::domain::priority::kPier});  // an area: no distance
            }
        });
        gps_.add([](std::vector<Place>& places) { places.push_back({"Muelle de pesca", kPier, kRodModel}); });
    }

    void detach() override {
        tasks_.core.getPlayers().getPlayerChangeDispatcher().removeEventHandler(this);
        tasks_.core.getPlayers().getPlayerTextDispatcher().removeEventHandler(this);
        tasks_.core.getPlayers().getPlayerDamageDispatcher().removeEventHandler(this);
    }

    /// The session is still registered: the hook can be resolved for the backend.
    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override { stop(player, ""); }

    void onPlayerDeath(IPlayer& player, IPlayer*, int) override { stop(player, ""); }

    void onPlayerStateChange(IPlayer& player, PlayerState state, PlayerState) override {
        if (state != PlayerState_OnFoot) stop(player, "Dejas de pescar.");
    }

    void onTick(TimePoint now) override {
        std::vector<int> ids;
        for (const auto& [id, trip] : trips_) ids.push_back(id);
        for (int id : ids) {
            IPlayer* player = tasks_.core.getPlayers().get(id);
            const auto it = trips_.find(id);
            if (it == trips_.end()) continue;
            Trip& trip = it->second;
            if (!player || !tasks_.sessions.find(trip.ticket)) {
                trips_.erase(it);
                continue;
            }
            if (!within(player->getPosition(), trip.from, 2.5f) || player->getState() != PlayerState_OnFoot) {
                stop(*player, "Recoges el sedal.");
            } else if (panels_.isOpen(*player)) {
                stop(*player, "Dejas de pescar.");
            } else if (trip.phase == Phase::Waiting && now >= trip.until) {
                hook(*player, trip);
            } else if ((trip.phase == Phase::Hooking || trip.phase == Phase::Landing) && now >= trip.until) {
                stop(*player, "La red no responde.");  // a reply that never came
            }
        }
    }

    bool onPlayerCommandText(IPlayer& player, StringView message) override {
        if (std::string_view(message.data(), message.size()) != "/pescar") return false;
        const auto ticket = tasks_.inWorld(player.getID());
        if (!ticket) return true;
        if (trips_.count(player.getID())) stop(player, "Recoges el sedal.");
        else if (atPier(player)) cast(player, *ticket);
        else PlayerTasks::fail(player, "Aquí no hay dónde pescar: busca el muelle en /gps.");
        return true;
    }

private:
    inline static const Vector3 kPier{rp::domain::places::pier().x, rp::domain::places::pier().y,
                                      rp::domain::places::pier().z};
    inline static const float kPierRadius = rp::domain::places::pierRadius();
    // Not checked on a client: see docs/beta.md.
    static constexpr int kRodModel = 18632;
    static constexpr int kRodSlot = 9;
    static constexpr int kRodBone = 6;  // right hand
    static constexpr std::chrono::seconds kReplyTime{15};

    enum class Phase { Waiting, Hooking, Fighting, Landing };

    struct Trip {
        rp::core::SessionTicket ticket;
        Phase phase = Phase::Waiting;
        TimePoint until;
        Vector3 from;
        unsigned epoch = 0;  // tells a late reply that its fight is over
    };

    struct Who {
        rp::domain::Credentials credentials;
        std::string character;
        rp::infrastructure::Position at;
    };

    static bool atPier(IPlayer& player) {
        return !player.getInterior() && !player.getVirtualWorld() &&
               within(player.getPosition(), kPier, kPierRadius) && player.getState() == PlayerState_OnFoot;
    }

    static std::optional<Who> whoIs(const rp::core::PlayerSession* session, IPlayer& player) {
        if (!session) return std::nullopt;
        const Vector3 at = player.getPosition();
        return Who{{session->accountId(), session->sessionToken()}, session->characterId(), {at.x, at.y, at.z}};
    }

    void cast(IPlayer& player, rp::core::SessionTicket ticket) {
        if (!atPier(player) || panels_.isOpen(player)) return;
        if (trips_.count(player.getID())) {
            PlayerTasks::say(player, "Ya tienes el sedal en el agua.");
            return;
        }
        const auto wait = std::chrono::milliseconds(std::uniform_int_distribution<int>(3000, 9000)(random_));
        trips_[player.getID()] = {ticket, Phase::Waiting, Time::now() + wait, player.getPosition(), ++epochs_};
        if (auto* objects = queryExtension<IPlayerObjectData>(player)) {
            objects->setAttachedObject(kRodSlot, {kRodModel, kRodBone, {0.1f, 0.02f, 0.0f}, {0.0f, 0.0f, 0.0f},
                                                  {1.0f, 1.0f, 1.0f}, Colour::White(), Colour::White()});
        }
        player.applyAnimation(AnimationData(4.1f, true, false, false, false, 0, "PED", "IDLE_stance"),
                              PlayerAnimationSyncType_Sync);
        player.playSound(1053, {0.0f, 0.0f, 0.0f});
        PlayerTasks::say(player, "Lanzas el sedal. Espera a que pique.");
        chat_.act(player, "lanza el sedal al agua");
    }

    /// Puts the player back as they were, whatever phase they were in. Safe to repeat.
    void tidy(IPlayer& player) {
        bar_.cancel(player);
        if (auto* objects = queryExtension<IPlayerObjectData>(player)) objects->removeAttachedObject(kRodSlot);
        player.clearAnimations(PlayerAnimationSyncType_Sync);
        player.setControllable(true);
    }

    /// Ends the trip for any reason. A fight under way is given up, and so is the hook if
    /// the backend was already asked about it.
    void stop(IPlayer& player, const std::string& message) {
        const auto it = trips_.find(player.getID());
        if (it == trips_.end()) return;
        const Trip trip = it->second;
        trips_.erase(it);  // the epoch is gone: a late reply finds nobody
        tidy(player);
        if (trip.phase == Phase::Fighting) giveUp(trip.ticket, player);
        if (!message.empty()) PlayerTasks::say(player, message);
    }

    /// Resolves a hook as lost, without waiting for anything or telling anyone.
    void giveUp(rp::core::SessionTicket ticket, IPlayer& player) {
        if (const auto who = whoIs(tasks_.sessions.find(ticket), player)) giveUp(*who);
    }

    void giveUp(const Who& who) {
        tasks_.io.dispatch([this, who] { return jobs_.land(who.credentials, who.character, who.at, false, 0).status(); },
                           [](rp::common::StatusCode) {});
    }

    void hook(IPlayer& player, Trip& trip) {
        const auto who = whoIs(tasks_.sessions.find(trip.ticket), player);
        if (!who) return;
        trip.phase = Phase::Hooking;
        trip.until = Time::now() + kReplyTime;
        const unsigned epoch = trip.epoch;
        tasks_.run(
            trip.ticket, [this, w = *who] { return jobs_.hook(w.credentials, w.character, w.at); },
            [this, epoch, w = *who](IPlayer& p, rp::core::SessionTicket, rp::jobs::HookResponse hooked) {
                const auto it = trips_.find(p.getID());
                const bool current = it != trips_.end() && it->second.epoch == epoch;
                const bool bite = hooked.status() == rp::common::STATUS_CODE_OK && hooked.bite();
                if (!current) {  // the trip ended while the backend thought about it
                    if (bite) giveUp(w);
                    return;
                }
                if (hooked.status() != rp::common::STATUS_CODE_OK) {
                    stop(p, hooked.message() + ".");
                } else if (!bite) {
                    stop(p, "El anzuelo salió vacío.");
                } else {
                    fight(p, it->second, hooked);
                }
            });
    }

    void fight(IPlayer& player, Trip& trip, const rp::jobs::HookResponse& hooked) {
        player.playSound(1056, {0.0f, 0.0f, 0.0f});
        const unsigned epoch = trip.epoch;
        const rp::domain::SkillParams params{hooked.fatigue_ms(), hooked.speed(), hooked.zone(), hooked.limit_ms()};
        const bool started = bar_.start(
            player, params, static_cast<std::uint32_t>(random_()),
            [this, epoch](IPlayer& p, SkillBar::Outcome outcome) { fightOver(p, epoch, outcome); });
        if (!started) {
            trip.phase = Phase::Fighting;  // so that stop() resolves the hook
            stop(player, "No puedes pelear con el pez ahora.");
            return;
        }
        trip.phase = Phase::Fighting;
        hud_.notice(player, "¡Pica! Mantén ESPACIO");
    }

    void fightOver(IPlayer& player, unsigned epoch, SkillBar::Outcome outcome) {
        const auto it = trips_.find(player.getID());
        if (it == trips_.end() || it->second.epoch != epoch || it->second.phase != Phase::Fighting) return;
        Trip& trip = it->second;
        const auto who = whoIs(tasks_.sessions.find(trip.ticket), player);
        if (!who) {
            trips_.erase(it);
            tidy(player);
            return;
        }
        trip.phase = Phase::Landing;
        trip.until = Time::now() + kReplyTime;
        tidy(player);  // the rod and the pose go as soon as the fight is over
        tasks_.run(
            trip.ticket,
            [this, w = *who, outcome] { return jobs_.land(w.credentials, w.character, w.at, outcome.won, outcome.durationMs); },
            [this, epoch](IPlayer& p, rp::core::SessionTicket, rp::jobs::CatchResponse caught) {
                const auto at = trips_.find(p.getID());
                if (at == trips_.end() || at->second.epoch != epoch) return;
                trips_.erase(at);
                landed(p, caught);
            });
    }

    void landed(IPlayer& player, const rp::jobs::CatchResponse& caught) {
        if (caught.status() != rp::common::STATUS_CODE_OK) {
            PlayerTasks::fail(player, caught.message() + ".");
            return;
        }
        showCash(player, caught.cash());
        if (caught.item_name().empty()) {
            hud_.notice(player, caught.message().empty() ? "Se escapó..." : caught.message());
        } else {
            chat_.act(player, "saca un pez del agua");
            const auto card = rp::domain::catchCard(caught.species().empty() ? caught.item_name() : caught.species(),
                                                    caught.weight_g(), caught.size(), caught.personal_best(),
                                                    caught.city_record());
            rp::common::Progress shown = caught.progress();
            auto* note = shown.add_notes();
            note->set_kind(card.best ? rp::common::NOTE_KIND_LEVEL : rp::common::NOTE_KIND_MONEY);
            note->set_title(card.title);
            note->set_text(card.text);
            announce(player, shown);
        }
        if (!caught.announce().empty()) {
            const std::string text = caught.announce();
            for (IPlayer* everyone : tasks_.core.getPlayers().players()) PlayerTasks::say(*everyone, text);
        }
    }

    PlayerTasks& tasks_;
    rp::infrastructure::JobGateway& jobs_;
    Interaction& interaction_;
    Hud& hud_;
    Gps& gps_;
    SkillBar& bar_;
    Panels& panels_;
    RoleplayChat& chat_;
    std::unordered_map<int, Trip> trips_;
    unsigned epochs_ = 0;
    std::mt19937 random_{std::random_device{}()};
};

}  // namespace rp::features
