#pragma once

#include <sdk.hpp>

#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

#include "domain/chat_command.hpp"
#include "domain/text_encoding.hpp"
#include "features/feature.hpp"

namespace rp::core {
class PlayerSession;
}

namespace rp::features {

class PlayerTasks;

/// Proximity chat: only people in the world, close by, hear each other.
class RoleplayChat final : public Feature, public PlayerTextEventHandler {
public:
    explicit RoleplayChat(PlayerTasks& tasks);

    /// Told when someone says or does something in character.
    void onSpoke(std::function<void(IPlayer&)> listener) { spoke_ = std::move(listener); }

    void attach() override;
    void detach() override;
    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override;

    /// What someone's body does after the server accepted it ("abre las puertas del autobús"),
    /// said like /me for whoever is close. At most one every few seconds per person; the rest
    /// are dropped. Say what anyone watching would see, nothing they could not.
    void act(IPlayer& player, const std::string& what);
    bool onPlayerText(IPlayer& player, StringView message) override;
    bool onPlayerCommandText(IPlayer& player, StringView message) override;
private:
    static rp::domain::ProximityRecipient locate(IPlayer& p);
    void send(IPlayer& sender, const rp::domain::ChatLine& line);
    void broadcast(IPlayer& sender, rp::domain::ChatType type, const std::string& utf8, float radius);

    PlayerTasks& tasks_;
    std::function<void(IPlayer&)> spoke_;
    std::unordered_map<int, rp::domain::FloodLimiter> limiters_;
    std::unordered_map<int, rp::domain::ActionGate> gates_;
};

}  // namespace rp::features
