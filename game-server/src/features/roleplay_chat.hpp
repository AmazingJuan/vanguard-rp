#pragma once

#include <sdk.hpp>

#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/session_registry.hpp"
#include "domain/chat_command.hpp"
#include "domain/text_encoding.hpp"
#include "features/feature.hpp"
#include "features/player_tasks.hpp"

namespace rp::features {

/// Proximity chat: only people in the world, close by, hear each other.
class RoleplayChat final : public Feature, public PlayerTextEventHandler {
public:
    explicit RoleplayChat(PlayerTasks& tasks)
        : tasks_(tasks) {}

    /// Told when someone says or does something in character.
    void onSpoke(std::function<void(IPlayer&)> listener) { spoke_ = std::move(listener); }

    void attach() override {
        tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
    }

    void detach() override {
        tasks_.core.getPlayers().getPlayerTextDispatcher().removeEventHandler(this);
    }

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override {
        limiters_.erase(player.getID());
        gates_.erase(player.getID());
    }

    /// What someone's body does after the server accepted it ("mete el paquete en la moto"),
    /// said like /me for whoever is close. At most one every few seconds per person; the rest
    /// are dropped. Say what anyone watching would see, nothing they could not.
    void act(IPlayer& player, const std::string& what) {
        if (!tasks_.inWorld(player.getID())) return;
        if (!gates_[player.getID()].allow(rp::domain::ActionGate::Clock::now())) return;
        broadcast(player, rp::domain::ChatType::Me, what + " *", rp::domain::ChatSystem::kDefaultRadius);
    }

    bool onPlayerText(IPlayer& player, StringView message) override {
        send(player, {rp::domain::ChatType::Normal, {message.data(), message.size()},
                      rp::domain::ChatSystem::kDefaultRadius});
        return false;  // never fall back to the global chat
    }

    bool onPlayerCommandText(IPlayer& player, StringView message) override {
        const std::string_view input{message.data(), message.size()};
        const auto line = rp::domain::parseChatCommand(input);
        if (!line) return false;
        if (line->text.empty()) PlayerTasks::fail(player, "Falta el texto. Mira /ayuda.");
        else send(player, *line);
        return true;
    }

private:
    static rp::domain::ProximityRecipient locate(IPlayer& p) {
        const Vector3 at = p.getPosition();
        return {p.getID(), {at.x, at.y, at.z}, p.getVirtualWorld(), static_cast<int>(p.getInterior())};
    }

    void send(IPlayer& sender, const rp::domain::ChatLine& line) {
        if (!tasks_.inWorld(sender.getID())) return;
        if (!limiters_[sender.getID()].allow(rp::domain::FloodLimiter::Clock::now())) {
            PlayerTasks::fail(sender, "Vas muy rápido, espera un momento.");
            return;
        }

        if (spoke_ && line.type != rp::domain::ChatType::OocLocal) spoke_(sender);
        broadcast(sender, line.type, rp::domain::clientToUtf8(line.text), line.radius);
    }

    void broadcast(IPlayer& sender, rp::domain::ChatType type, const std::string& utf8, float radius) {
        std::vector<rp::domain::ProximityRecipient> candidates;
        for (IPlayer* other : tasks_.core.getPlayers().players()) {
            if (tasks_.inWorld(other->getID())) candidates.push_back(locate(*other));
        }
        const StringView name = sender.getName();
        const std::string message =
            rp::domain::ChatSystem::formatMessage(type, std::string(name.data(), name.size()), utf8);
        for (int id : rp::domain::ChatSystem::filterRecipientsInRange(locate(sender), candidates, radius)) {
            if (IPlayer* recipient = tasks_.core.getPlayers().get(id)) {
                PlayerTasks::say(*recipient, message, rp::domain::ChatSystem::colourOf(type));
            }
        }
    }

    PlayerTasks& tasks_;
    std::function<void(IPlayer&)> spoke_;
    std::unordered_map<int, rp::domain::FloodLimiter> limiters_;
    std::unordered_map<int, rp::domain::ActionGate> gates_;
};

}  // namespace rp::features
