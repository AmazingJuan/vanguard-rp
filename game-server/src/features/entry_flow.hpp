#pragma once

#include <sdk.hpp>

#include <Server/Components/Classes/classes.hpp>
#include <Server/Components/Dialogs/dialogs.hpp>

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "core/async_dispatcher.hpp"
#include "core/session_registry.hpp"
#include "domain/character.hpp"
#include "domain/text_encoding.hpp"
#include "infrastructure/backend_client.hpp"

namespace rp::features {

/// From connecting to standing in the world: password, character and spawn.
class EntryFlow final : public PlayerDialogEventHandler, public PlayerSpawnEventHandler {
public:
    EntryFlow(ICore& core, rp::core::SessionRegistry& sessions, rp::core::AsyncDispatcher& io,
              rp::infrastructure::BackendClient& backend)
        : core_(core), sessions_(sessions), io_(io), backend_(backend) {}

    void begin(IPlayer& player) {
        if (player.isBot()) return;
        const auto ticket = sessions_.connect(player.getID());
        auto& entry = entries_[player.getID()];
        entry = Entry{};
        const StringView name = player.getName();
        entry.username = std::string(name.data(), name.size());

        player.setSpectating(true);  // hides the class selection screen
        sessions_.find(ticket)->transitionTo(rp::core::SessionState::Authenticating);
        run(ticket, [this, user = entry.username] { return backend_.accountExists(user); },
            [this](IPlayer& p, rp::core::SessionTicket, bool exists) {
                entries_[p.getID()].registering = !exists;
                askPassword(p);
            });
    }

    void end(int playerId) { entries_.erase(playerId); }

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
        if (it == entries_.end() || !it->second.pending) return;  // a respawn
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
        setSpawn(player, data.skin, {1172.0f, -1323.3f, 15.4f}, 270.0f);
        say(player, "Bienvenido a Vanguard RP, " + data.name + ".");
    }

private:
    static constexpr int kNoDialog = -1;
    static constexpr int kPassword = 9001;
    static constexpr int kList = 9002;
    static constexpr int kName = 9003;
    static constexpr int kMaxAttempts = 3;
    static constexpr std::size_t kMaxCharacters = 3;
    static constexpr int kDefaultSkin = 26;

    struct Entry {
        rp::core::SessionTicket ticket{};
        std::string username;
        bool registering = false;
        int attempts = 0;
        int expected = kNoDialog;
        std::vector<rp::domain::CharacterSummary> characters;
        std::optional<rp::domain::CharacterData> pending;
    };

    /// Runs a backend call and resumes only if that same connection is still there.
    template <typename Work, typename Done, typename Orphan = std::nullptr_t>
    void run(rp::core::SessionTicket ticket, Work work, Done done, Orphan orphan = nullptr) {
        entries_[ticket.playerId].ticket = ticket;
        using Result = std::invoke_result_t<Work>;
        io_.dispatch(
            [work = std::move(work)]() mutable {
                std::pair<std::optional<Result>, std::string> out;
                try {
                    out.first = work();
                } catch (const std::exception& e) {
                    out.second = e.what();
                }
                return out;
            },
            [this, ticket, done = std::move(done), orphan = std::move(orphan)](
                std::pair<std::optional<Result>, std::string> out) mutable {
                IPlayer* player = core_.getPlayers().get(ticket.playerId);
                if (!player || !sessions_.find(ticket)) {
                    // The player left while we waited: undo what the call acquired.
                    if constexpr (!std::is_same_v<Orphan, std::nullptr_t>) {
                        if (out.first) orphan(std::move(*out.first));
                    }
                    return;
                }
                if (!out.first) {
                    core_.printLn("[rp] %s", out.second.c_str());
                    say(*player, "El servidor no está disponible. Vuelve a intentarlo en un momento.");
                    player->kick();
                    return;
                }
                done(*player, ticket, std::move(*out.first));
            });
    }

    void show(IPlayer& player, int id, DialogStyle style, const std::string& title,
              const std::string& body, const std::string& accept) {
        auto* dialogs = queryExtension<IPlayerDialogData>(player);
        if (!dialogs) return;
        entries_[player.getID()].expected = id;
        const auto t = rp::domain::utf8ToClient(title);
        const auto b = rp::domain::utf8ToClient(body);
        const auto a = rp::domain::utf8ToClient(accept);
        dialogs->show(player, id, style, StringView(t.data(), t.size()),
                      StringView(b.data(), b.size()), StringView(a.data(), a.size()), "Salir");
    }

    void say(IPlayer& player, const std::string& text) {
        const auto t = rp::domain::utf8ToClient(text);
        player.sendClientMessage(Colour::White(), StringView(t.data(), t.size()));
    }

    void askPassword(IPlayer& player, const std::string& error = "") {
        const Entry& e = entries_[player.getID()];
        const std::string body = (error.empty() ? "" : error + "\n\n") +
            (e.registering ? "No hay cuenta para " + e.username + ".\nElige una contraseña (mínimo 6 caracteres):"
                           : "Escribe la contraseña de " + e.username + ":");
        show(player, kPassword, DialogStyle_PASSWORD, e.registering ? "Registro" : "Entrar", body,
             e.registering ? "Registrar" : "Entrar");
    }

    void submitPassword(IPlayer& player, rp::core::SessionTicket ticket, const std::string& password) {
        const Entry& e = entries_[player.getID()];
        PeerAddress::AddressString address;
        PeerAddress::ToString(player.getNetworkData().networkID.address, address);
        const StringView view(address);

        run(ticket,
            [this, user = e.username, password, registering = e.registering,
             ip = std::string(view.data(), view.size())] {
                return registering ? backend_.registerAccount(user, password, ip)
                                   : backend_.login(user, password, ip);
            },
            [this](IPlayer& p, rp::core::SessionTicket t, rp::domain::AuthResult result) {
                using rp::domain::AuthStatus;
                Entry& entry = entries_[p.getID()];
                if (result.status == AuthStatus::AlreadyOnline) {
                    say(p, "Esa cuenta ya está conectada.");
                    p.kick();
                    return;
                }
                if (result.status != AuthStatus::Ok) {
                    if (++entry.attempts >= kMaxAttempts) {
                        p.kick();
                        return;
                    }
                    askPassword(p, entry.registering
                        ? "No se pudo registrar. Usa 6 a 64 caracteres y un nick de 3 a 24."
                        : "Contraseña incorrecta.");
                    return;
                }
                auto* session = sessions_.find(t);
                session->bindAccount(result.credentials.accountId, result.credentials.token);
                session->transitionTo(rp::core::SessionState::CharacterSelect);
                listCharacters(p, t);
            },
            [this](rp::domain::AuthResult result) {
                if (result.status != rp::domain::AuthStatus::Ok) return;
                io_.dispatch([this, who = result.credentials] { backend_.logout(who.accountId, who.token); },
                             [] {});
            });
    }

    rp::domain::Credentials credentials(rp::core::SessionTicket ticket) {
        const auto* session = sessions_.find(ticket);
        return {session->accountId(), session->sessionToken()};
    }

    void listCharacters(IPlayer&, rp::core::SessionTicket ticket) {
        run(ticket, [this, who = credentials(ticket)] { return backend_.listCharacters(who); },
            [this](IPlayer& p, rp::core::SessionTicket, std::vector<rp::domain::CharacterSummary> list) {
                entries_[p.getID()].characters = std::move(list);
                if (entries_[p.getID()].characters.empty()) askName(p);
                else showList(p);
            });
    }

    void showList(IPlayer& player) {
        const auto& characters = entries_[player.getID()].characters;
        std::string body;
        for (const auto& c : characters) body += c.name + "\n";
        if (characters.size() < kMaxCharacters) body += "Crear personaje nuevo";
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
        } else if (characters.size() < kMaxCharacters) {
            askName(player);
        } else {
            showList(player);
        }
    }

    void createCharacter(IPlayer&, rp::core::SessionTicket ticket, const std::string& name) {
        run(ticket,
            [this, who = credentials(ticket), name] {
                return backend_.createCharacter(who, name, kDefaultSkin);
            },
            [this](IPlayer& p, rp::core::SessionTicket t, rp::domain::CreateResult result) {
                using rp::domain::CreateStatus;
                if (result.status == CreateStatus::NameTaken) askName(p, "Ese nombre ya existe.");
                else if (result.status == CreateStatus::InvalidName) askName(p, "Formato no válido.");
                else load(t, result.characterId);
            });
    }

    void load(rp::core::SessionTicket ticket, const std::string& characterId) {
        sessions_.find(ticket)->transitionTo(rp::core::SessionState::LoadingCharacter);
        run(ticket,
            [this, who = credentials(ticket), characterId] {
                return backend_.loadCharacter(who, characterId);
            },
            [this](IPlayer& p, rp::core::SessionTicket t, rp::domain::CharacterData data) {
                auto* session = sessions_.find(t);
                if (p.setName(StringView(data.name.data(), data.name.size())) == EPlayerNameStatus::Taken) {
                    say(p, "Ese personaje ya está en el servidor.");
                    p.kick();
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

    ICore& core_;
    rp::core::SessionRegistry& sessions_;
    rp::core::AsyncDispatcher& io_;
    rp::infrastructure::BackendClient& backend_;
    std::unordered_map<int, Entry> entries_;
};

}  // namespace rp::features
