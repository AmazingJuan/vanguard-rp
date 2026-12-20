#include "features/hand.hpp"

#include <Server/Components/Objects/objects.hpp>

#include "features/player_tasks.hpp"

namespace rp::features {

void Hand::attach() { tasks_.core.getPlayers().getPlayerChangeDispatcher().addEventHandler(this); }

void Hand::detach() { tasks_.core.getPlayers().getPlayerChangeDispatcher().removeEventHandler(this); }

void Hand::onPlayerStateChange(IPlayer& player, PlayerState, PlayerState) { draw(player); }

void Hand::weaponOut(IPlayer& player, bool out) {
    if (out) armed_.insert(player.getID());
    else armed_.erase(player.getID());
    draw(player);
}

void Hand::hold(IPlayer& player, int model) {
    auto& held = held_[player.getID()];
    if (held == model) return;
    held = model;
    draw(player);
}

void Hand::draw(IPlayer& player) {
    const auto it = held_.find(player.getID());
    auto* objects = queryExtension<IPlayerObjectData>(player);
    if (it == held_.end() || !objects) return;
    const int model = it->second;
    if (!model || armed_.count(player.getID()) || player.getState() != PlayerState_OnFoot) {
        if (objects->hasAttachedObject(kSlot)) objects->removeAttachedObject(kSlot);
        return;
    }
    objects->setAttachedObject(kSlot, {model, kRightHand, {0.1f, 0.02f, 0.0f}, {0.0f, 0.0f, 0.0f},
                                       {1.0f, 1.0f, 1.0f}, Colour::White(), Colour::White()});
}

}  // namespace rp::features
