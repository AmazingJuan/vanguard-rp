#pragma once

#include <sdk.hpp>

#include <string>

#include "core/session_registry.hpp"
#include "domain/admin_command.hpp"
#include "features/feature.hpp"

namespace rp::infrastructure {
class AdminGateway;
}

namespace rp::features {

class PlayerTasks;
class Spectator;

/// Carries out staff commands once the backend has authorized them.
class StaffCommands final : public Feature, public PlayerTextEventHandler {
public:
    StaffCommands(PlayerTasks& tasks, rp::infrastructure::AdminGateway& admin, Spectator& spectator);
    void attach() override;
    void detach() override;
    bool onPlayerCommandText(IPlayer& player, StringView message) override;

    /// Carries it out only once the backend allows it, which also records it.
    void perform(rp::core::SessionTicket actor, rp::domain::StaffAction action, rp::core::SessionTicket target,
                 const std::string& reason = {}, int hours = 0);
private:
    void moveNextTo(IPlayer& who, IPlayer& where);
    void apply(IPlayer& staff, rp::core::SessionTicket target, rp::domain::StaffAction action);

    PlayerTasks& tasks_;
    rp::infrastructure::AdminGateway& admin_;
    Spectator& spectator_;
};

}  // namespace rp::features
