#pragma once

#include <sdk.hpp>

#include <Server/Components/Objects/objects.hpp>

#include <chrono>
#include <optional>
#include <random>
#include <string>
#include <unordered_map>

#include "core/session_registry.hpp"
#include "domain/character.hpp"
#include "domain/fishing.hpp"
#include "domain/places.hpp"
#include "domain/skill.hpp"
#include "features/feature.hpp"
#include "features/skill_bar.hpp"
#include "infrastructure/job_gateway.hpp"
#include "jobs/jobs.pb.h"

namespace rp::core {
class PlayerSession;
}

namespace rp::features {

class Gps;
class Hand;
class Weapons;
class Hud;
class Interaction;
class Panels;
class PlayerTasks;
class RoleplayChat;

/// Fishing at the pier: rod in hand, wait, the backend says what bit, fight it on the skill bar,
/// land it. Whatever ends it (death, leaving, a vehicle, a window, the pier, a failed call) goes
/// through `stop`, which puts the player back as they were and resolves the hook.
class Fishing final : public Feature, public PlayerChangeEventHandler,
                public PlayerDamageEventHandler, public PlayerTextEventHandler {
public:
    Fishing(PlayerTasks& tasks, rp::infrastructure::JobGateway& jobs, Hand& hand, Weapons& weapons,
            Interaction& interaction, Hud& hud, Gps& gps, SkillBar& bar, Panels& panels, RoleplayChat& chat);

    /// Whether the line is in the water (the fight, the wait): nothing else should start meanwhile.
    bool busy(IPlayer& player) const { return trips_.count(player.getID()) > 0; }

    void attach() override;
    void detach() override;

    /// The session is still registered: the hook can be resolved for the backend.
    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override { stop(player, ""); }

    void onPlayerDeath(IPlayer& player, IPlayer*, int) override { stop(player, ""); }

    void onPlayerStateChange(IPlayer& player, PlayerState state, PlayerState) override;
    void onTick(TimePoint now) override;
    bool onPlayerCommandText(IPlayer& player, StringView message) override;

private:
    inline static const Vector3 kPier{rp::domain::places::pier().x, rp::domain::places::pier().y,
                                      rp::domain::places::pier().z};
    inline static const float kPierRadius = rp::domain::places::pierRadius();
    // Not checked on a client: see docs/beta.md.
    static constexpr int kRodModel = 18632;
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

    static bool atPier(IPlayer& player);
    static std::optional<Who> whoIs(const rp::core::PlayerSession* session, IPlayer& player);
    /// The backend takes the rod out of the bag, and only then the line goes in.
    void cast(IPlayer& player, rp::core::SessionTicket ticket);
    void castOff(IPlayer& player, rp::core::SessionTicket ticket);

    /// Puts the player back as they were, whatever phase they were in. Safe to repeat.
    void tidy(IPlayer& player);

    /// Ends the trip for any reason. A fight under way is given up, and so is the hook if
    /// the backend was already asked about it.
    void stop(IPlayer& player, const std::string& message);

    /// Resolves a hook as lost, without waiting for anything or telling anyone.
    void giveUp(rp::core::SessionTicket ticket, IPlayer& player);
    void giveUp(const Who& who);
    void hook(IPlayer& player, Trip& trip);
    void fight(IPlayer& player, Trip& trip, const rp::jobs::HookResponse& hooked);
    void fightOver(IPlayer& player, unsigned epoch, SkillBar::Outcome outcome);
    void landed(IPlayer& player, const rp::jobs::CatchResponse& caught);

    PlayerTasks& tasks_;
    rp::infrastructure::JobGateway& jobs_;
    Hand& hand_;
    Weapons& weapons_;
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
