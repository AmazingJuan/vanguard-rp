#pragma once

#include <sdk.hpp>

#include <Server/Components/Dialogs/dialogs.hpp>

#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "core/session_registry.hpp"
#include "domain/character.hpp"
#include "domain/text_encoding.hpp"
#include "features/feature.hpp"

namespace rp::core {
class PlayerSession;
}

namespace rp::infrastructure {
class AccountGateway;
class CharacterGateway;
}

namespace rp::features {

class PlayerTasks;
class Respawn;

/// From connecting to standing in the world: password, character and spawn.
class EntryFlow final : public Feature,
                        public PlayerDialogEventHandler,
                        public PlayerSpawnEventHandler {
public:
    EntryFlow(PlayerTasks& tasks, IDialogsComponent* dialogs, Respawn& respawn,
              rp::infrastructure::AccountGateway& accounts,
              rp::infrastructure::CharacterGateway& characters);

    /// Told when someone has just appeared with their character.
    void onArrived(std::function<void(rp::core::SessionTicket)> listener) { arrived_ = std::move(listener); }

    void attach() override;
    void detach() override;
    void onJoin(IPlayer& player) override;
    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override;
    void onDialogResponse(IPlayer& player, int dialogId, DialogResponse response, int listItem,
                          StringView inputText) override;
    void onPlayerSpawn(IPlayer& player) override;

private:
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
    };

    void show(IPlayer& player, int id, DialogStyle style, const std::string& title,
              const std::string& body, const std::string& accept);
    void askPassword(IPlayer& player, const std::string& error = "");
    void submitPassword(IPlayer& player, rp::core::SessionTicket ticket, const std::string& password);
    rp::domain::Credentials credentials(rp::core::SessionTicket ticket);
    void listCharacters(IPlayer&, rp::core::SessionTicket ticket);
    void showList(IPlayer& player);
    void askName(IPlayer& player, const std::string& error = "");
    void pickCharacter(IPlayer& player, rp::core::SessionTicket ticket, int item);
    void createCharacter(IPlayer&, rp::core::SessionTicket ticket, const std::string& name);
    void load(rp::core::SessionTicket ticket, const std::string& characterId);

    PlayerTasks& tasks_;
    IDialogsComponent* dialogs_;
    Respawn& respawn_;
    rp::infrastructure::AccountGateway& accounts_;
    rp::infrastructure::CharacterGateway& characters_;
    std::unordered_map<int, Entry> entries_;
    std::function<void(rp::core::SessionTicket)> arrived_;
};

}  // namespace rp::features
