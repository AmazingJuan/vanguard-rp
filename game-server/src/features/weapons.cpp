#include "features/weapons.hpp"

#include <Server/Components/Objects/objects.hpp>

#include "core/player_session.hpp"
#include "features/dialogs.hpp"
#include "features/doors.hpp"
#include "features/hand.hpp"
#include "features/hud.hpp"
#include "features/player_tasks.hpp"
#include "infrastructure/inventory_gateway.hpp"

namespace rp::features {

namespace {

bool playing(IPlayer& player) {
    const PlayerState state = player.getState();
    return state == PlayerState_OnFoot || state == PlayerState_Driver || state == PlayerState_Passenger;
}

rp::domain::Credentials credentialsOf(const rp::core::PlayerSession& s) { return {s.accountId(), s.sessionToken()}; }

}  // namespace

void Weapons::attach() {
    auto& players = tasks_.core.getPlayers();
    players.getPlayerUpdateDispatcher().addEventHandler(this);
    players.getPlayerSpawnDispatcher().addEventHandler(this);
    players.getPlayerDamageDispatcher().addEventHandler(this);
    players.getPlayerChangeDispatcher().addEventHandler(this);
    players.getPlayerTextDispatcher().addEventHandler(this);
}

void Weapons::detach() {
    auto& players = tasks_.core.getPlayers();
    players.getPlayerUpdateDispatcher().removeEventHandler(this);
    players.getPlayerSpawnDispatcher().removeEventHandler(this);
    players.getPlayerDamageDispatcher().removeEventHandler(this);
    players.getPlayerChangeDispatcher().removeEventHandler(this);
    players.getPlayerTextDispatcher().removeEventHandler(this);
}

void Weapons::onTick(TimePoint now) {
    if (now < nextSave_) return;
    nextSave_ = now + std::chrono::seconds(30);
    tasks_.sessions.forEach([this](rp::core::SessionTicket ticket, rp::core::PlayerSession&) {
        const auto it = carried_.find(ticket.playerId);
        if (it != carried_.end() && it->second.arsenal.takeUnsaved()) sync(ticket);
    });
}

void Weapons::sync(rp::core::SessionTicket ticket, Then then) {
    const auto* session = tasks_.sessions.find(ticket);
    if (!session) return;
    std::vector<rp::domain::Weapon> left;
    if (const auto it = carried_.find(ticket.playerId); it != carried_.end()) left = it->second.arsenal.all();
    tasks_.run(ticket,
        [this, who = credentialsOf(*session), character = session->characterId(), left = std::move(left)] {
            return inventory_.syncWeapons(who, character, left);
        },
        [this, then = std::move(then)](IPlayer& p, rp::core::SessionTicket t, std::vector<rp::domain::Weapon> weapons) {
            if (carried_[p.getID()].arsenal.sync(std::move(weapons), Time::now())) restore(p);
            if (then) then(p, t);
        });
}

std::function<void()> Weapons::saver(IPlayer& player, const rp::core::PlayerSession& session) const {
    const auto it = carried_.find(player.getID());
    if (it == carried_.end() || it->second.arsenal.all().empty()) return [] {};
    return [this, who = credentialsOf(session), character = session.characterId(), left = it->second.arsenal.all()] {
        inventory_.syncWeapons(who, character, left);
    };
}

void Weapons::restore(IPlayer& player) {
    const auto it = carried_.find(player.getID());
    if (it == carried_.end()) return;
    auto& arsenal = it->second.arsenal;
    const auto* before = arsenal.byGameId(out(player));
    player.resetWeapons();
    for (const auto& w : arsenal.all()) {
        if (w.rounds > 0) player.giveWeapon(WeaponSlotData(static_cast<uint8_t>(w.gameId), static_cast<uint32_t>(w.rounds)));
    }
    arsenal.given(Time::now());
    // Being given a weapon takes it out: back to what they had in their hands.
    choose(player, before && before->rounds > 0 ? before->gameId : 0);
}

int Weapons::out(IPlayer& player) const {
    const auto it = carried_.find(player.getID());
    if (it != carried_.end() && Time::now() < it->second.chosenUntil) return it->second.chosen;
    return static_cast<int>(player.getArmedWeapon());
}

void Weapons::choose(IPlayer& player, int gameId) {
    auto& carried = carried_[player.getID()];
    carried.chosen = carried.seen = gameId;
    carried.chosenUntil = Time::now() + std::chrono::seconds(1);
    player.setArmedWeapon(static_cast<uint32_t>(gameId));
    hand_.weaponOut(player, gameId != 0);
    showBack(player);
}

void Weapons::arm(IPlayer& player, const std::string& key) {
    const auto it = carried_.find(player.getID());
    const auto* weapon = it == carried_.end() ? nullptr : it->second.arsenal.byKey(key);
    if (weapon && weapon->rounds > 0) choose(player, weapon->gameId);
}

void Weapons::putAway(IPlayer& player) {
    if (out(player)) choose(player, 0);
}

std::string Weapons::drawn(IPlayer& player) const {
    const auto it = carried_.find(player.getID());
    const auto* weapon = it == carried_.end() ? nullptr : it->second.arsenal.byGameId(out(player));
    return weapon ? weapon->key : std::string();
}

void Weapons::describe(IPlayer& player, rp::domain::Bag& bag) const {
    const auto it = carried_.find(player.getID());
    if (it == carried_.end()) return;
    const std::string inHand = drawn(player);
    for (auto& item : bag.items) {
        const auto* weapon = it->second.arsenal.byKey(item.key);
        if (!weapon) continue;
        item.detail = rp::domain::roundsText(weapon->rounds);
        item.held = item.key == inHand;
    }
}

bool Weapons::allows(IPlayer& player, int gameId, TimePoint now) const {
    const auto it = carried_.find(player.getID());
    return it == carried_.end() ? gameId == 0 : it->second.arsenal.allows(gameId, now);
}

bool Weapons::onPlayerUpdate(IPlayer& player, TimePoint now) {
    const auto it = carried_.find(player.getID());
    if (it == carried_.end() || !playing(player)) return true;
    auto& carried = it->second;
    if (const int weapon = out(player); weapon != carried.seen) {  // the wheel
        carried.seen = weapon;
        hand_.weaponOut(player, weapon != 0);
        showBack(player);
    }
    if (now >= carried.nextCount) {
        carried.nextCount = now + std::chrono::milliseconds(250);
        count(player, carried, now);
    }
    return true;
}

void Weapons::count(IPlayer& player, Carried& carried, TimePoint now) {
    using rp::domain::Arsenal;
    bool tooMany = false;
    // A copy: reporting changes what is being looked at.
    for (const auto& weapon : std::vector<rp::domain::Weapon>(carried.arsenal.all())) {
        std::optional<int> bullets;
        for (const auto& slot : player.getWeapons()) {
            if (slot.id == weapon.gameId) bullets = static_cast<int>(slot.ammo);
        }
        const auto seen = carried.arsenal.report(weapon.gameId, bullets, now);
        if (seen == Arsenal::Seen::Empty) hud_.notice(player, "Sin balas. Pulsa N y toca un cargador");
        tooMany = tooMany || seen == Arsenal::Seen::TooMany;
    }
    if (tooMany) restore(player);
}

void Weapons::onPlayerSpawn(IPlayer& player) {
    const auto it = carried_.find(player.getID());
    if (it == carried_.end()) return;
    // Back with everything put away.
    it->second.chosen = 0;
    it->second.chosenUntil = Time::now() + std::chrono::seconds(1);
    restore(player);
}

void Weapons::onPlayerDeath(IPlayer& player, IPlayer*, int) {
    const auto it = carried_.find(player.getID());
    const auto ticket = tasks_.inWorld(player.getID());
    if (it == carried_.end() || !ticket) return;
    // `seen`, not what the game says now: the dead hold nothing.
    const auto* weapon = it->second.arsenal.byGameId(it->second.seen);
    if (!weapon) return;
    const auto* session = tasks_.sessions.find(*ticket);
    auto at = Doors::spotOf(player);
    at.z -= 0.6f;
    tasks_.run(*ticket,
        [this, save = saver(player, *session), who = credentialsOf(*session), character = session->characterId(),
         key = weapon->key, at] {
            save();
            return inventory_.drop(who, character, key, at);
        },
        [this](IPlayer& p, rp::core::SessionTicket t, rp::infrastructure::ItemResult result) {
            if (!result.ok) return;
            PlayerTasks::say(p, "Se te cayó: " + result.itemName + ".");
            sync(t);
            if (fell_) fell_();
        });
}

void Weapons::showBack(IPlayer& player) {
    auto* objects = queryExtension<IPlayerObjectData>(player);
    const auto it = carried_.find(player.getID());
    if (!objects || it == carried_.end()) return;
    int model = 0;
    if (player.getState() == PlayerState_OnFoot) {
        for (const auto& w : it->second.arsenal.all()) {
            if (w.isLong && w.gameId != it->second.seen) model = w.model;
        }
    }
    if (!model) {
        if (objects->hasAttachedObject(kBackSlot)) objects->removeAttachedObject(kBackSlot);
        return;
    }
    objects->setAttachedObject(kBackSlot, {model, kSpine, {0.0f, -0.15f, 0.0f}, {0.0f, 24.0f, 0.0f},
                                           {1.0f, 1.0f, 1.0f}, Colour::White(), Colour::White()});
}

bool Weapons::onPlayerCommandText(IPlayer& player, StringView message) {
    if (std::string_view(message.data(), message.size()) != "/armas") return false;
    if (const auto ticket = tasks_.inWorld(player.getID())) openWorkshop(*ticket);
    return true;
}

void Weapons::openWorkshop(rp::core::SessionTicket ticket) {
    const auto* session = tasks_.sessions.find(ticket);
    if (!session) return;
    tasks_.run(ticket,
        [this, who = credentialsOf(*session), character = session->characterId()] {
            return inventory_.creatable(who, character);
        },
        [this](IPlayer& p, rp::core::SessionTicket, rp::infrastructure::Shop made) {
            if (!made.message.empty()) {
                PlayerTasks::fail(p, made.message + ".");
                return;
            }
            std::vector<std::string> rows;
            for (const auto& item : made.forSale) rows.push_back(item.name);
            dialogs_.list(p, "Crear para tu mochila", rows,
                          [this, items = made.forSale](IPlayer&, rp::core::SessionTicket t, const DialogReply& reply) {
                              if (reply.item < 0 || static_cast<std::size_t>(reply.item) >= items.size()) return;
                              make(t, items[reply.item].key);
                          });
        });
}

void Weapons::make(rp::core::SessionTicket ticket, const std::string& key) {
    const auto* session = tasks_.sessions.find(ticket);
    if (!session) return;
    tasks_.run(ticket,
        [this, who = credentialsOf(*session), character = session->characterId(), key] {
            return inventory_.create(who, character, key);
        },
        [this](IPlayer& p, rp::core::SessionTicket t, rp::infrastructure::ItemResult result) {
            if (!result.ok) {
                PlayerTasks::fail(p, result.message + ".");
                return;
            }
            hud_.notice(p, "Creaste: " + result.itemName);
            sync(t);
            openWorkshop(t);  // several magazines are several clicks
        });
}

}  // namespace rp::features
