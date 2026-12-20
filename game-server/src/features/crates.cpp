#include "features/crates.hpp"

#include "core/player_session.hpp"
#include "domain/interaction_rank.hpp"
#include "domain/layout.hpp"
#include "domain/lying.hpp"
#include "domain/theme.hpp"
#include "features/doors.hpp"
#include "features/hand.hpp"
#include "features/hud.hpp"
#include "features/interaction.hpp"
#include "features/panels.hpp"
#include "features/player_tasks.hpp"
#include "features/roleplay_chat.hpp"
#include "features/weapons.hpp"
#include "infrastructure/inventory_gateway.hpp"

namespace rp::features {

namespace {

rp::domain::Credentials credentialsOf(const rp::core::PlayerSession& s) { return {s.accountId(), s.sessionToken()}; }

}  // namespace

void Crates::attach() {
    auto& players = tasks_.core.getPlayers();
    players.getPlayerUpdateDispatcher().addEventHandler(this);
    players.getPlayerDamageDispatcher().addEventHandler(this);
    players.getPlayerChangeDispatcher().addEventHandler(this);
    if (vehicles_) vehicles_->getEventDispatcher().addEventHandler(this);
    hand_.onChange([this](IPlayer& player, int model) { changed(player, model); });
    interaction_.add([this](IPlayer& player, rp::core::SessionTicket, std::vector<Option>& options) {
        if (!carrying(player)) return;
        options.push_back({"Dejar la caja", [this](IPlayer& p, rp::core::SessionTicket) {
                               const auto at = rp::domain::inFront(Doors::spotOf(p));
                               if (blocksDoor(at)) PlayerTasks::fail(p, "Aquí no: taparías la puerta.");
                               else putDown(p, at, true);
                           },
                           rp::domain::Role::Primary, rp::domain::priority::kLoad});
    });
}

void Crates::detach() {
    auto& players = tasks_.core.getPlayers();
    players.getPlayerUpdateDispatcher().removeEventHandler(this);
    players.getPlayerDamageDispatcher().removeEventHandler(this);
    players.getPlayerChangeDispatcher().removeEventHandler(this);
    if (vehicles_) vehicles_->getEventDispatcher().removeEventHandler(this);
}

void Crates::onTick(TimePoint) {
    if (left_.exchange(false) && ground_.refresh) ground_.refresh();
}

void Crates::changed(IPlayer& player, int model) {
    const bool now = rp::domain::isCrateModel(model);
    if (now == carrying(player)) return;
    if (now) {
        boarding_.erase(player.getID());
        loads_[player.getID()].last = Doors::spotOf(player);
        weapons_.suspend(player, true);
        return;  // the pose comes with the next update
    }
    loads_.erase(player.getID());
    if (!boarding_.count(player.getID())) lowerArms(player);  // an animation now would stop them getting in
    weapons_.suspend(player, false);
}

bool Crates::onPlayerUpdate(IPlayer& player, TimePoint now) {
    if (const auto b = boarding_.find(player.getID());
        b != boarding_.end() && now >= b->second && player.getState() == PlayerState_OnFoot) {
        boarding_.erase(b);  // they never got in
        if (!carrying(player)) lowerArms(player);
    }
    const auto it = loads_.find(player.getID());
    if (it == loads_.end() || player.getState() != PlayerState_OnFoot) return true;
    it->second.last = Doors::spotOf(player);
    if (now < it->second.droppingUntil) return true;
    if ((player.getKeyData().keys & Key::FIRE) && now >= it->second.nextStill) {  // the button held down
        it->second.nextStill = now + std::chrono::milliseconds(250);
        holdStill(player);
    }
    if (now < it->second.nextPose) return true;
    it->second.nextPose = now + std::chrono::milliseconds(500);
    // Falling, a door or a respawn can take the pose away.
    if (player.getAction() != SpecialAction_Carry) player.setAction(SpecialAction_Carry);
    return true;
}

void Crates::holdStill(IPlayer& player) {
    player.clearAnimations(PlayerAnimationSyncType_Sync);
    player.setAction(SpecialAction_Carry);
}

void Crates::lowerArms(IPlayer& player) {
    player.setAction(SpecialAction_None);
    player.applyAnimation(AnimationData(4.0f, false, false, false, false, 1, "CARRY", "crry_prtial"),
                          PlayerAnimationSyncType_Sync);
}

void Crates::onPlayerKeyStateChange(IPlayer& player, uint32_t newKeys, uint32_t oldKeys) {
    if (!(newKeys & Key::FIRE) || (oldKeys & Key::FIRE) || player.getState() != PlayerState_OnFoot) return;
    const auto it = loads_.find(player.getID());
    if (it == loads_.end() || Time::now() < it->second.droppingUntil) return;
    it->second.nextStill = Time::now() + std::chrono::milliseconds(250);
    holdStill(player);
}

void Crates::onPlayerEnterVehicle(IPlayer& player, IVehicle& vehicle, bool) {
    if (!carrying(player)) return;
    boarding_[player.getID()] = Time::now() + std::chrono::seconds(6);
    player.setAction(SpecialAction_None);
    const Vector3 to = vehicle.getPosition();
    putDown(player, rp::domain::awayFrom(Doors::spotOf(player), to.x, to.y), true);  // not in their way
}

void Crates::onPlayerStateChange(IPlayer& player, PlayerState state, PlayerState) {
    // Put inside without walking up to it.
    if (state != PlayerState_Driver && state != PlayerState_Passenger) return;
    if (const auto it = loads_.find(player.getID()); it != loads_.end()) {
        putDown(player, rp::domain::atFeet(it->second.last), true);
    }
    if (boarding_.erase(player.getID())) lowerArms(player);
}

void Crates::onPlayerDeath(IPlayer& player, IPlayer*, int) {
    putDown(player, rp::domain::atFeet(Doors::spotOf(player)), false);
}

bool Crates::blocksDoor(const rp::domain::Spot& at) const {
    auto waist = at;
    waist.z += rp::domain::kDropBelowWaist;
    return rp::domain::doorAt(doors_.all(), waist).door != nullptr;
}

void Crates::putDown(IPlayer& player, const rp::domain::Spot& at, bool told) {
    const auto it = loads_.find(player.getID());
    const auto ticket = tasks_.inWorld(player.getID());
    if (it == loads_.end() || !ticket || Time::now() < it->second.droppingUntil) return;
    it->second.droppingUntil = Time::now() + std::chrono::seconds(3);
    const auto* session = tasks_.sessions.find(*ticket);
    tasks_.run(*ticket,
        [this, who = credentialsOf(*session), character = session->characterId(), at] {
            return inventory_.drop(who, character, "", at);
        },
        [this, told](IPlayer& p, rp::core::SessionTicket, rp::infrastructure::ItemResult result) {
            if (!result.ok) {
                PlayerTasks::fail(p, result.message + ".");
                return;
            }
            hand_.hold(p, result.handModel);
            if (told) {
                chat_.act(p, "deja una caja en el suelo");
                hud_.notice(p, "Dejaste: " + result.itemName);
            } else {
                PlayerTasks::say(p, "Se te cayó: " + result.itemName + ".");
            }
            if (ground_.refresh) ground_.refresh();
        });
}

std::function<void()> Crates::leaver(IPlayer& player, const rp::core::PlayerSession& session) {
    const auto it = loads_.find(player.getID());
    if (it == loads_.end()) return [] {};
    return [this, who = credentialsOf(session), character = session.characterId(), at = rp::domain::atFeet(it->second.last)] {
        inventory_.drop(who, character, "", at);
        left_ = true;
    };
}

bool Crates::near(IPlayer& player, int groundId) {
    if (ground_.reaches && ground_.reaches(player, groundId)) return true;
    panels_.close(player);
    PlayerTasks::fail(player, "La caja ya no está a tu alcance.");
    return false;
}

void Crates::open(IPlayer& player, rp::core::SessionTicket ticket, int groundId) {
    if (!near(player, groundId)) return;
    const auto* session = tasks_.sessions.find(ticket);
    if (!session) return;
    tasks_.run(ticket,
        [this, who = credentialsOf(*session), character = session->characterId(), groundId] {
            return inventory_.crate(who, character, groundId);
        },
        [this, groundId](IPlayer& p, rp::core::SessionTicket, rp::domain::Crate crate) {
            if (crate.ok) {
                show(p, groundId, crate);
                return;
            }
            PlayerTasks::fail(p, crate.message + ".");
            if (ground_.refresh) ground_.refresh();
        });
}

void Crates::show(IPlayer& player, int groundId, const rp::domain::Crate& crate) {
    namespace theme = rp::domain::theme;
    namespace screen = rp::domain::screen;
    panels_.show(player, [&](Panels::Canvas& canvas) {
        canvas.window(screen::kCrate, crate.name, [this](IPlayer& p, rp::core::SessionTicket) { panels_.close(p); });
        if (canvas.graphic()) canvas.model(screen::kCratePortrait, crate.model, theme::kCard, "", {});
        canvas.heading({screen::kCrateTextX, screen::kCrate.y + 34.0f},
                       std::to_string(crate.count) + " / " + std::to_string(crate.capacity), 1.8f, theme::kGold);
        canvas.text({screen::kCrateTextX, screen::kCrate.y + 62.0f}, "Llevas: " + std::to_string(crate.carried), 1.1f,
                    theme::kText);

        const auto button = [&](rp::domain::Rect at, const std::string& label, const std::string& refusal, bool into,
                                int quantity) {
            if (refusal.empty()) {
                canvas.button(at, label, theme::kCardChosen, theme::kText,
                              [this, groundId, into, quantity, weapons = crate.weapons](IPlayer& p, rp::core::SessionTicket t) {
                                  move(p, t, groundId, into, quantity, weapons);
                              });
                return;
            }
            // Off, with the reason: under it in the window, beside it in the plain one.
            canvas.button(at, canvas.graphic() ? label : label + " - " + refusal, theme::kCard, theme::kMuted,
                          [refusal](IPlayer& p, rp::core::SessionTicket) { PlayerTasks::fail(p, refusal + "."); });
        };
        if (crate.weapons) {
            button(screen::crateWide(0), "Sacar una", crate.takeRefusal, false, 1);
            button(screen::crateWide(1), "Meter la tuya", crate.putRefusal, true, 1);
        } else {
            button(screen::crateButton(0, 0), "Sacar 1", crate.takeRefusal, false, 1);
            button(screen::crateButton(0, 1), "Sacar 5", crate.takeRefusal, false, 5);
            button(screen::crateButton(1, 0), "Meter 1", crate.putRefusal, true, 1);
            button(screen::crateButton(1, 1), "Meter todos", crate.putRefusal, true, 0);
        }
        std::size_t row = 0;
        for (const auto* refusal : {&crate.takeRefusal, &crate.putRefusal}) {
            const auto at = screen::crateReason(row++);
            // Also when there is none: the window keeps its shape and only the words change.
            canvas.text({at.x, at.y}, theme::fit(*refusal, screen::kCrateReasonChars), 0.85f, theme::kMuted);
        }
        canvas.button(screen::crateCarry(), "Cargar en brazos", theme::kGold, theme::kPanel,
                      [this, groundId](IPlayer& p, rp::core::SessionTicket t) {
                          if (!near(p, groundId)) return;
                          panels_.close(p);
                          ground_.pickUp(p, t, groundId);
                      });
    });
}

void Crates::move(IPlayer& player, rp::core::SessionTicket ticket, int groundId, bool into, int quantity, bool weapons) {
    if (!near(player, groundId)) return;
    const auto* session = tasks_.sessions.find(ticket);
    if (!session) return;
    tasks_.run(ticket,
        [this, save = weapons_.saver(player, *session),
         who = credentialsOf(*session), character = session->characterId(), groundId, into, quantity] {
            save();
            return inventory_.moveCrate(who, character, groundId, into, quantity);
        },
        [this, groundId, into, weapons, window = panels_.serialOf(player)](IPlayer& p, rp::core::SessionTicket t,
                                                                           rp::domain::Crate crate) {
            const bool looking = window && panels_.serialOf(p) == window;
            if (!crate.ok) {
                PlayerTasks::fail(p, crate.message + ".");
                if (looking) open(p, t, groundId);  // someone else may have changed it
                return;
            }
            hud_.notice(p, crate.message);
            weapons_.sync(t);  // magazines too: it counts how many are left
            if (weapons) chat_.act(p, into ? "guarda algo en una caja" : "saca algo de una caja");
            if (looking) show(p, groundId, crate);
            if (ground_.refresh) ground_.refresh();
        });
}

}  // namespace rp::features
