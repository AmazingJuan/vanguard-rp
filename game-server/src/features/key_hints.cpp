#include "features/key_hints.hpp"

#include "core/player_session.hpp"
#include "features/dialogs.hpp"
#include "features/draw.hpp"
#include "features/interaction.hpp"
#include "features/player_tasks.hpp"

namespace rp::features {

KeyHints::KeyHints(PlayerTasks& tasks, Interaction& interaction, Dialogs& dialogs)
    : tasks_(tasks), interaction_(interaction), dialogs_(dialogs) {
    interaction_.onAction([this](IPlayer& player) { refresh(player); });
}

void KeyHints::refresh(IPlayer& player) {
    invalid_.insert(player.getID());
    shown_[player.getID()].looked.reset();
}

void KeyHints::onTick(TimePoint now) {
    const bool full = now - last_ >= std::chrono::milliseconds(250);
    if (full) last_ = now;
    for (IPlayer* player : tasks_.core.getPlayers().players()) {
        const auto ticket = tasks_.inWorld(player->getID());
        if (!ticket) continue;
        if (!full && invalid_.erase(player->getID()) == 0) {
            // Between full looks, only a window opening or closing is worth one.
            const auto it = shown_.find(player->getID());
            if (it == shown_.end() || !it->second.looked || it->second.looked->dialog == dialogs_.isOpen(*player)) {
                continue;
            }
        }
        invalid_.erase(player->getID());
        update(*player, *ticket);
    }
}

void KeyHints::onLeave(IPlayer& player, const rp::core::PlayerSession&) {
    shown_.erase(player.getID());  // the client drops its text draws with it
    invalid_.erase(player.getID());
}

rp::domain::Look KeyHints::lookOf(IPlayer& player, bool dialog) {
    const Vector3 at = player.getPosition();
    return {at.x, at.y, at.z, static_cast<int>(player.getInterior()), player.getVirtualWorld(),
            static_cast<int>(player.getState()), dialog};
}

void KeyHints::update(IPlayer& player, rp::core::SessionTicket ticket) {
    Shown& now = shown_[player.getID()];
    const bool dialog = dialogs_.isOpen(player);
    const rp::domain::Look look = lookOf(player, dialog);
    const auto since = std::chrono::duration_cast<std::chrono::milliseconds>(Time::now() - now.at).count();
    if (!rp::domain::needsLook(now.looked, look, since)) return;
    now.looked = look;
    now.at = Time::now();
    std::string wanted;
    if (player.getState() == PlayerState_OnFoot && !dialog) {
        if (const auto action = interaction_.actionFor(player, ticket)) wanted = rp::domain::keyHint(action->label);
    }
    if (wanted == now.text) return;
    auto* draws = queryExtension<IPlayerTextDrawData>(player);
    if (!draws) return;
    for (int id : now.ids) {
        if (id >= 0) draws->release(id);
    }
    now.ids.clear();
    now.text = wanted;
    if (wanted.empty()) return;
    namespace theme = rp::domain::theme;
    now.ids = {draw::box(*draws, rp::domain::screen::kHint, theme::kPanel),
               draw::text(*draws, {226.0f, kTop + 3.5f}, "F", 1.0f, theme::kGold),
               draw::text(*draws, {240.0f, kTop + 3.5f}, wanted, 1.0f, theme::kText)};
}

}  // namespace rp::features
