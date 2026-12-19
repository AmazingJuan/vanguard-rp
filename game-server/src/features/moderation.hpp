#pragma once

#include <sdk.hpp>

#include <string>
#include <utility>
#include <vector>

#include "core/session_registry.hpp"
#include "domain/moderation_command.hpp"
#include "features/feature.hpp"
#include "infrastructure/moderation_gateway.hpp"
#include "moderation/moderation.pb.h"

namespace rp::features {

class Dialogs;
class Interaction;
class Neighbour;
class PlayerTasks;
class StaffCommands;

/// Reports from players, and the staff tools to deal with them without leaving the game.
class Moderation final : public Feature, public PlayerTextEventHandler {
public:
    Moderation(PlayerTasks& tasks, rp::infrastructure::ModerationGateway& moderation, Dialogs& dialogs,
               Interaction& interaction, StaffCommands& staff);
    void attach() override;
    void detach() override;

    /// Someone entered the world: the staff hears about it if they are being watched.
    void arrived(rp::core::SessionTicket ticket);
    bool onPlayerCommandText(IPlayer& player, StringView message) override;
private:
    static void rules(IPlayer& player);

    using Gateway = rp::infrastructure::ModerationGateway;
    using Stub = Gateway::Stub;

    Gateway::Request request(rp::core::SessionTicket ticket);

    /// Sends a request and shows whatever comes back: lines here, a notice to the staff.
    void send(rp::core::SessionTicket ticket, Gateway::Method method, Gateway::Request r, bool typed = true);
    void askReason(IPlayer& player, const Neighbour& other);
    void report(rp::core::SessionTicket reporter, rp::core::SessionTicket target, const std::string& reason);
    void showReports(rp::core::SessionTicket ticket);
    void handle(IPlayer& player, const rp::moderation::Report& report);

    PlayerTasks& tasks_;
    rp::infrastructure::ModerationGateway& moderation_;
    Dialogs& dialogs_;
    Interaction& interaction_;
    StaffCommands& staff_;
};

}  // namespace rp::features
