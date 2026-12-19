#pragma once

#include <sdk.hpp>

#include <Server/Components/Classes/classes.hpp>
#include <Server/Components/Dialogs/dialogs.hpp>

#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "domain/character.hpp"
#include "domain/text_encoding.hpp"
#include "features/feature.hpp"
#include "features/player_tasks.hpp"
#include "infrastructure/account_gateway.hpp"
#include "infrastructure/character_gateway.hpp"

namespace rp::features {

/// From connecting to standing in the world: password, character and spawn.
class EntryFlow final : public Feature,
                        public PlayerDialogEventHandler,
                        public PlayerSpawnEventHandler,
                        public ClassEventHandler,
                        public PlayerDamageEventHandler {
public:
    EntryFlow(PlayerTasks& tasks, IDialogsComponent* dialogs, IClassesComponent* classes,
              rp::infrastructure::AccountGateway& accounts,
              rp::infrastructure::CharacterGateway& characters)
        : tasks_(tasks), dialogs_(dialogs), classes_(classes), accounts_(accounts), characters_(characters) {}

    void attach() override {
        tasks_.core.getPlayers().getPlayerSpawnDispatcher().addEventHandler(this);
        tasks_.core.getPlayers().getPlayerDamageDispatcher().addEventHandler(this);
        if (dialogs_) dialogs_->getEventDispatcher().addEventHandler(this);
        else tasks_.core.printLn("[rp] the Dialogs component is required to log in");
        if (classes_) classes_->getEventDispatcher().addEventHandler(this);
    }

    void detach() override {
        tasks_.core.getPlayers().getPlayerSpawnDispatcher().removeEventHandler(this);
        tasks_.core.getPlayers().getPlayerDamageDispatcher().removeEventHandler(this);
        if (dialogs_) dialogs_->getEventDispatcher().removeEventHandler(this);
        if (classes_) classes_->getEventDispatcher().removeEventHandler(this);
    }

    void onJoin(IPlayer& player) override {
        if (player.isBot()) return;
        const auto ticket = tasks_.sessions.connect(player.getID());
        auto& entry = entries_[player.getID()];
        entry = Entry{};
        entry.ticket = ticket;
        const StringView name = player.getName();
        entry.username = std::string(name.data(), name.size());

        player.setSpectating(true);  // hides the class selection screen
        tasks_.sessions.find(ticket)->transitionTo(rp::core::SessionState::Authenticating);
        tasks_.run(ticket, [this, user = entry.username] { return accounts_.accountExists(user); },
                   [this](IPlayer& p, rp::core::SessionTicket, bool exists) {
                       entries_[p.getID()].registering = !exists;
                       askPassword(p);
                   });
    }

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override {
        entries_.erase(player.getID());
    }

    void onDialogResponse(IPlayer& player, int dialogId, DialogResponse response, int listItem,
                          StringView inputText) override {
        const auto it = entries_.find(player.getID());
        if (it == entries_.end() || it->second.expected != dialogId) return;  // stale or forged
        it->second.expected = kNoDialog;

        if (response != DialogResponse_Left) {
            player.kick();
            return;
        }
        const std::string input =
            rp::domain::clientToUtf8({inputText.data(), inputText.size()});
        const auto ticket = it->second.ticket;

        if (dialogId == kPassword) submitPassword(player, ticket, input);
        if (dialogId == kList) pickCharacter(player, ticket, listItem);
        if (dialogId == kName) createCharacter(player, ticket, input);
    }

    void onPlayerSpawn(IPlayer& player) override {
        const auto it = entries_.find(player.getID());
        if (it == entries_.end()) return;
        if (!it->second.pending) {
            if (it->second.respawn) placeAt(player, *it->second.respawn);
            return;
        }
        const rp::domain::CharacterData data = *std::exchange(it->second.pending, std::nullopt);

        const auto& s = data.state;
        player.setInterior(s.interior);
        player.setVirtualWorld(s.virtualWorld);
        player.setHealth(s.health);
        player.setArmour(s.armor);
        player.resetMoney();
        player.giveMoney(data.cash);
        player.setCameraBehind();

        // Dying sends the player to the hospital, not back to where they logged in.
        it->second.respawn = data.respawn;
        it->second.skin = data.skin;
        setSpawn(player, data.skin, {data.respawn.x, data.respawn.y, data.respawn.z},
                 data.respawn.angle);
        PlayerTasks::say(player, "Bienvenido a Vanguard RP, " + data.name + ".");
    }

    /// Hand the client its respawn point as it dies, so it comes back on its own
    /// without ever showing class selection.
    void onPlayerDeath(IPlayer& player, IPlayer*, int) override {
        const auto it = entries_.find(player.getID());
        if (it == entries_.end() || !it->second.respawn) return;
        const auto& at = *it->second.respawn;
        setSpawn(player, it->second.skin, {at.x, at.y, at.z}, at.angle);
        tasks_.core.printLn("[rp] player %d died", player.getID());
    }

    /// The client asks for a class again after some deaths. With none defined, open.mp
    /// would replace the spawn point with its default one, so put ours back.
    bool onPlayerRequestClass(IPlayer& player, unsigned int) override {
        const auto it = entries_.find(player.getID());
        if (it == entries_.end() || !it->second.respawn || it->second.pending) return true;
        const auto& at = *it->second.respawn;
        setSpawn(player, it->second.skin, {at.x, at.y, at.z}, at.angle);
        tasks_.core.printLn("[rp] class requested by %d after spawning; respawning", player.getID());
        const auto ticket = it->second.ticket;
        // Next tick: open.mp still has to answer this request.
        tasks_.io.dispatch([] {}, [this, ticket] {
            if (!tasks_.sessions.find(ticket)) return;
            if (IPlayer* p = tasks_.core.getPlayers().get(ticket.playerId)) p->spawn();
        });
        return true;
    }

private:
    /// Moves the player explicitly instead of trusting the client's spawn info.
    void placeAt(IPlayer& player, const rp::domain::SpawnPoint& at) {
        player.setInterior(0);
        player.setVirtualWorld(0);
        player.setPosition({at.x, at.y, at.z});
        player.setRotation(GTAQuat(0.0f, 0.0f, at.angle));
        player.setHealth(100.0f);
        player.setCameraBehind();
        tasks_.core.printLn("[rp] player %d respawned at %.1f %.1f %.1f", player.getID(), at.x, at.y, at.z);
    }

    static constexpr int kNoDialog = -1;
    static constexpr int kPassword = 9001;
    static constexpr int kList = 9002;
    static constexpr int kName = 9003;

    struct Entry {
        rp::core::SessionTicket ticket{};
        std::string username;
        bool registering = false;
        int expected = kNoDialog;
        std::vector<rp::domain::CharacterSummary> characters;
        bool canCreate = false;
        std::optional<rp::domain::CharacterData> pending;
        std::optional<rp::domain::SpawnPoint> respawn;  // set once in the world
        int skin = 0;
    };

    void show(IPlayer& player, int id, DialogStyle style, const std::string& title,
              const std::string& body, const std::string& accept) {
        auto* dialog = queryExtension<IPlayerDialogData>(player);
        if (!dialog) return;
        entries_[player.getID()].expected = id;
        const auto t = rp::domain::utf8ToClient(title);
        const auto b = rp::domain::utf8ToClient(body);
        const auto a = rp::domain::utf8ToClient(accept);
        dialog->show(player, id, style, StringView(t.data(), t.size()),
                      StringView(b.data(), b.size()), StringView(a.data(), a.size()), "Salir");
    }

    void askPassword(IPlayer& player, const std::string& error = "") {
        const Entry& e = entries_[player.getID()];
        const std::string body = (error.empty() ? "" : error + "\n\n") +
            (e.registering ? "No hay cuenta para " + e.username + ".\nElige una contraseña:"
                           : "Escribe la contraseña de " + e.username + ":");
        show(player, kPassword, DialogStyle_PASSWORD, e.registering ? "Registro" : "Entrar", body,
             e.registering ? "Registrar" : "Entrar");
    }

    void submitPassword(IPlayer& player, rp::core::SessionTicket ticket, const std::string& password) {
        const Entry& e = entries_[player.getID()];
        PeerAddress::AddressString address;
        PeerAddress::ToString(player.getNetworkData().networkID.address, address);
        const StringView view(address);

        tasks_.run(ticket,
            [this, user = e.username, password, registering = e.registering,
             ip = std::string(view.data(), view.size())] {
                return registering ? accounts_.registerAccount(user, password, ip)
                                   : accounts_.login(user, password, ip);
            },
            [this](IPlayer& p, rp::core::SessionTicket t, rp::domain::AuthResult result) {
                using rp::domain::AuthStatus;
                if (result.status == AuthStatus::AlreadyOnline ||
                    result.status == AuthStatus::TooManyAttempts ||
                    result.status == AuthStatus::Banned) {
                    PlayerTasks::say(p, result.message + ".");
                    tasks_.kickSoon(t);
                    return;
                }
                if (result.status != AuthStatus::Ok) {
                    askPassword(p, result.message + ".");
                    return;
                }
                auto* session = tasks_.sessions.find(t);
                session->bindAccount(result.credentials.accountId, result.credentials.token);
                session->transitionTo(rp::core::SessionState::CharacterSelect);
                listCharacters(p, t);
            },
            [this](rp::domain::AuthResult result) {
                if (result.status != rp::domain::AuthStatus::Ok) return;
                tasks_.io.dispatch([this, who = result.credentials] { accounts_.logout(who.accountId, who.token); },
                             [] {});
            });
    }

    rp::domain::Credentials credentials(rp::core::SessionTicket ticket) {
        const auto* session = tasks_.sessions.find(ticket);
        return {session->accountId(), session->sessionToken()};
    }

    void listCharacters(IPlayer&, rp::core::SessionTicket ticket) {
        tasks_.run(ticket, [this, who = credentials(ticket)] { return characters_.listCharacters(who); },
            [this](IPlayer& p, rp::core::SessionTicket, rp::domain::CharacterList list) {
                entries_[p.getID()].characters = std::move(list.characters);
                entries_[p.getID()].canCreate = list.canCreate;
                if (entries_[p.getID()].characters.empty()) askName(p);
                else showList(p);
            });
    }

    void showList(IPlayer& player) {
        const auto& characters = entries_[player.getID()].characters;
        std::string body;
        for (const auto& c : characters) body += c.name + "\n";
        if (entries_[player.getID()].canCreate) body += "Crear personaje nuevo";
        show(player, kList, DialogStyle_LIST, "Tus personajes", body, "Elegir");
    }

    void askName(IPlayer& player, const std::string& error = "") {
        show(player, kName, DialogStyle_INPUT, "Personaje nuevo",
             (error.empty() ? "" : error + "\n\n") + "Escribe su nombre como Nombre_Apellido:",
             "Crear");
    }

    void pickCharacter(IPlayer& player, rp::core::SessionTicket ticket, int item) {
        const auto& characters = entries_[player.getID()].characters;
        if (item >= 0 && static_cast<std::size_t>(item) < characters.size()) {
            load(ticket, characters[item].id);
        } else if (entries_[player.getID()].canCreate) {
            askName(player);
        } else {
            showList(player);
        }
    }

    void createCharacter(IPlayer&, rp::core::SessionTicket ticket, const std::string& name) {
        tasks_.run(ticket,
            [this, who = credentials(ticket), name] {
                return characters_.createCharacter(who, name);
            },
            [this](IPlayer& p, rp::core::SessionTicket t, rp::domain::CreateResult result) {
                if (result.ok) load(t, result.characterId);
                else askName(p, result.message + ".");
            });
    }

    void load(rp::core::SessionTicket ticket, const std::string& characterId) {
        tasks_.sessions.find(ticket)->transitionTo(rp::core::SessionState::LoadingCharacter);
        tasks_.run(ticket,
            [this, who = credentials(ticket), characterId] {
                return characters_.loadCharacter(who, characterId);
            },
            [this](IPlayer& p, rp::core::SessionTicket t, rp::domain::CharacterData data) {
                auto* session = tasks_.sessions.find(t);
                if (p.setName(StringView(data.name.data(), data.name.size())) == EPlayerNameStatus::Taken) {
                    PlayerTasks::say(p, "Ese personaje ya está en el servidor.");
                    tasks_.kickSoon(t);
                    return;
                }
                session->bindCharacter(data.id);
                session->transitionTo(rp::core::SessionState::InGame);

                const auto& s = data.state;
                setSpawn(p, data.skin, {s.x, s.y, s.z}, s.angle);
                entries_[p.getID()].pending = std::move(data);
                p.setSpectating(false);  // leaving spectator mode spawns the player
            });
    }

    static void setSpawn(IPlayer& player, int skin, Vector3 position, float angle) {
        if (auto* classData = queryExtension<IPlayerClassData>(player)) {
            classData->setSpawnInfo(PlayerClass(skin, TEAM_NONE, position, angle, WeaponSlots{}));
        }
    }

    PlayerTasks& tasks_;
    IDialogsComponent* dialogs_;
    IClassesComponent* classes_;
    rp::infrastructure::AccountGateway& accounts_;
    rp::infrastructure::CharacterGateway& characters_;
    std::unordered_map<int, Entry> entries_;
};

}  // namespace rp::features
