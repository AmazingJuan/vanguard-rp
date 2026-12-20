#include "features/anticheat.hpp"

#include "core/player_session.hpp"
#include "features/player_tasks.hpp"
#include "infrastructure/admin_gateway.hpp"

namespace rp::features {

void Anticheat::attach() {
    tasks_.core.getPlayers().getPlayerUpdateDispatcher().addEventHandler(this);
    tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
}

void Anticheat::detach() {
    tasks_.core.getPlayers().getPlayerUpdateDispatcher().removeEventHandler(this);
    tasks_.core.getPlayers().getPlayerTextDispatcher().removeEventHandler(this);
}

void Anticheat::onLeave(IPlayer& player, const rp::core::PlayerSession&) {
    seen_.erase(player.getID());
    tasks_.forget(player.getID());
}

bool Anticheat::onPlayerUpdate(IPlayer& player, TimePoint now) {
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
    if (const int weapon = static_cast<int>(player.getArmedWeapon()); weapon && !(allowed_ && allowed_(player, weapon, now))) {
        player.resetWeapons();
        if (restore_) restore_(player);
        caught(player, "armas", "arma " + std::to_string(weapon), now);
    }
    // Nothing on this server hands out jetpacks.
    if (player.getAction() == SpecialAction_Jetpack) {
        player.setAction(SpecialAction_None);
        caught(player, "jetpack", "jetpack", now);
    }
    return true;
}

bool Anticheat::onPlayerCommandText(IPlayer& player, StringView) {
    const auto now = Time::now();
    if (seen_[player.getID()].commands.add(now) > kCommandsPerWindow) {
        caught(player, "spam", "demasiados comandos", now);
    }
    return false;
}

void Anticheat::caught(IPlayer& player, const std::string& kind, const std::string& detail, TimePoint now,
                       bool counts) {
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

}  // namespace rp::features
