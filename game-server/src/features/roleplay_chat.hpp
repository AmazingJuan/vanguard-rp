#pragma once

#include <sdk.hpp>

#include <string>
#include <unordered_map>
#include <vector>

#include "core/session_registry.hpp"
#include "domain/chat_command.hpp"
#include "domain/text_encoding.hpp"

namespace rp::features {

/// Proximity chat: only people in the world, close by, hear each other.
class RoleplayChat final : public PlayerTextEventHandler {
public:
    RoleplayChat(ICore& core, rp::core::SessionRegistry& sessions)
        : core_(core), sessions_(sessions) {}

    void end(int playerId) { limiters_.erase(playerId); }

    bool onPlayerText(IPlayer& player, StringView message) override {
        send(player, {rp::domain::ChatType::Normal, {message.data(), message.size()},
                      rp::domain::ChatSystem::kDefaultRadius});
        return false;  // never fall back to the global chat
    }

    bool onPlayerCommandText(IPlayer& player, StringView message) override {
        const std::string_view input{message.data(), message.size()};
        if (input == "/ayuda") {
            tell(player, "Chat: /me /do /b (fuera de rol) /g (gritar) /s (susurrar)");
            return true;
        }
        const auto line = rp::domain::parseChatCommand(input);
        if (!line) return false;
        if (line->text.empty()) tell(player, "Falta el texto. Escribe /ayuda.");
        else send(player, *line);
        return true;
    }

private:
    static constexpr std::size_t kClientLineLimit = 144;

    void tell(IPlayer& player, const std::string& utf8) {
        auto text = rp::domain::utf8ToClient(utf8);
        if (text.size() > kClientLineLimit) text.resize(kClientLineLimit);
        player.sendClientMessage(Colour::White(), StringView(text.data(), text.size()));
    }

    static rp::domain::ProximityRecipient locate(IPlayer& p) {
        const Vector3 at = p.getPosition();
        return {p.getID(), {at.x, at.y, at.z}, p.getVirtualWorld(), static_cast<int>(p.getInterior())};
    }

    bool inWorld(int playerId) const {
        const auto* session = sessions_.current(playerId);
        return session && session->state() == rp::core::SessionState::InGame;
    }

    void send(IPlayer& sender, const rp::domain::ChatLine& line) {
        if (!inWorld(sender.getID())) return;
        if (!limiters_[sender.getID()].allow(rp::domain::FloodLimiter::Clock::now())) {
            tell(sender, "Vas muy rápido, espera un momento.");
            return;
        }

        std::vector<rp::domain::ProximityRecipient> candidates;
        for (IPlayer* other : core_.getPlayers().players()) {
            if (inWorld(other->getID())) candidates.push_back(locate(*other));
        }

        const StringView name = sender.getName();
        const std::string message = rp::domain::ChatSystem::formatMessage(
            line.type, std::string(name.data(), name.size()),
            rp::domain::clientToUtf8(line.text));
        for (int id : rp::domain::ChatSystem::filterRecipientsInRange(locate(sender), candidates,
                                                                      line.radius)) {
            if (IPlayer* recipient = core_.getPlayers().get(id)) tell(*recipient, message);
        }
    }

    ICore& core_;
    rp::core::SessionRegistry& sessions_;
    std::unordered_map<int, rp::domain::FloodLimiter> limiters_;
};

}  // namespace rp::features
