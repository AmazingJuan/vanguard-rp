#pragma once

#include <sdk.hpp>

#include <chrono>
#include <string>
#include <unordered_map>
#include <vector>

#include "domain/anticheat.hpp"
#include "features/feature.hpp"
#include "features/player_tasks.hpp"
#include "infrastructure/admin_gateway.hpp"

namespace rp::features {

/// Puts back what a client changes on its own and tells the staff. Three strikes in a
/// minute is a kick.
class Anticheat final : public Feature, public PlayerUpdateEventHandler, public PlayerTextEventHandler {
public:
    Anticheat(PlayerTasks& tasks, rp::infrastructure::AdminGateway& admin) : tasks_(tasks), admin_(admin) {}

    void attach() override {
        tasks_.core.getPlayers().getPlayerUpdateDispatcher().addEventHandler(this);
        tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
    }

    void detach() override {
        tasks_.core.getPlayers().getPlayerUpdateDispatcher().removeEventHandler(this);
        tasks_.core.getPlayers().getPlayerTextDispatcher().removeEventHandler(this);
    }

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override {
        seen_.erase(player.getID());
        tasks_.forget(player.getID());
    }

    bool onPlayerUpdate(IPlayer& player, TimePoint now) override {
        const PlayerState state = player.getState();
        if (state != PlayerState_OnFoot && state != PlayerState_Driver && state != PlayerState_Passenger) return true;
        if (!tasks_.inWorld(player.getID())) return true;
        rp::domain::Watch& watch = tasks_.watch(player.getID());

        const Vector3 at = player.getPosition();
        if (const auto back = watch.moved({at.x, at.y, at.z}, state != PlayerState_OnFoot, now)) {
            player.setPosition({back->x, back->y, back->z});
            caught(player, "desplazamiento", "salto imposible", now);
        }
        if (const auto real = watch.claims({player.getHealth(), player.getArmour()}, now)) {
            player.setHealth(real->health);
            player.setArmour(real->armour);
            // Not a strike: the game's own vending machines heal on the client's side.
            Seen& seen = seen_[player.getID()];
            if (now - seen.lastHeal > std::chrono::seconds(30)) {
                seen.lastHeal = now;
                caught(player, "vida", "vida o chaleco sin motivo", now, false);
            }
        }
        // Nothing on this server hands out weapons or jetpacks yet.
        if (const auto weapon = player.getArmedWeapon()) {
            player.resetWeapons();
            caught(player, "armas", "arma " + std::to_string(weapon), now);
        }
        if (player.getAction() == SpecialAction_Jetpack) {
            player.setAction(SpecialAction_None);
            caught(player, "jetpack", "jetpack", now);
        }
        return true;
    }

    bool onPlayerCommandText(IPlayer& player, StringView) override {
        const auto now = Time::now();
        if (seen_[player.getID()].commands.add(now) > kCommandsPerWindow) {
            caught(player, "spam", "demasiados comandos", now);
        }
        return false;
    }

private:
    static constexpr int kStrikes = 3;
    static constexpr int kCommandsPerWindow = 15;

    struct Seen {
        rp::domain::Window strikes{std::chrono::seconds(60)};
        rp::domain::Window commands{std::chrono::seconds(5)};
        TimePoint lastReport{};
        TimePoint lastHeal{};
    };

    /// One strike a second at most: a single glitch is seen in many updates.
    void caught(IPlayer& player, const std::string& kind, const std::string& detail, TimePoint now,
                bool counts = true) {
        const auto ticket = tasks_.inWorld(player.getID());
        if (!ticket) return;
        Seen& seen = seen_[player.getID()];
        if (now - seen.lastReport < std::chrono::seconds(1)) return;
        seen.lastReport = now;
        const bool out = counts && seen.strikes.add(now) >= kStrikes;

        const auto* session = tasks_.sessions.find(*ticket);
        const StringView nick = player.getName();
        const std::string who = std::string(nick.data(), nick.size()) + " (" + std::to_string(player.getID()) + ")";
        tasks_.core.printLn("[rp] anticheat %s: %s%s", who.c_str(), detail.c_str(), out ? " (expulsado)" : "");
        tasks_.io.dispatch(
            [this, account = session->accountId(), character = session->characterId(), kind,
             text = detail + (out ? " (expulsado)" : "")] { return admin_.reportCheat(account, character, kind, text); },
            [this, line = "[Anticheat] " + who + ": " + detail](std::vector<std::string> staff) {
                tasks_.tell(staff, line);
            });
        if (out) {
            PlayerTasks::fail(player, "El anticheat te expulsó del servidor.");
            tasks_.kickSoon(*ticket, "anticheat");
        }
    }

    PlayerTasks& tasks_;
    rp::infrastructure::AdminGateway& admin_;
    std::unordered_map<int, Seen> seen_;
};

}  // namespace rp::features
