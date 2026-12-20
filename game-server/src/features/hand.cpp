#include "features/hand.hpp"

#include <Server/Components/Objects/objects.hpp>

#include "domain/crate.hpp"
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
    if (changed_) changed_(player, model);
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
    // Crates hang from the right hand and reach the left one in the carrying pose, so they move with the arms.
    if (model == rp::domain::kWeaponCrateModel) {
        objects->setAttachedObject(kSlot, {model, kRightHand, {0.1f, 0.2f, -0.3f}, {-120.0f, -20.0f, -5.0f},
                                           {0.75f, 0.75f, 0.75f}, Colour::White(), Colour::White()});
        return;
    }
    if (model == rp::domain::kAmmoCrateModel) {
        objects->setAttachedObject(kSlot, {model, kRightHand, {0.05f, 0.1f, -0.2f}, {-115.0f, -15.0f, 75.0f},
                                           {1.0f, 1.0f, 1.0f}, Colour::White(), Colour::White()});
        return;
    }
    objects->setAttachedObject(kSlot, {model, kRightHand, {0.1f, 0.02f, 0.0f}, {0.0f, 0.0f, 0.0f},
                                       {1.0f, 1.0f, 1.0f}, Colour::White(), Colour::White()});
}

}  // namespace rp::features
