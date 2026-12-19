#pragma once

#include <sdk.hpp>

#include <string>
#include <vector>

#include "core/session_registry.hpp"
#include "domain/hud_text.hpp"
#include "features/feature.hpp"

namespace rp::infrastructure {
class AdminGateway;
}

namespace rp::features {

class Dialogs;
class Gps;
class Place;
class PlayerTasks;

/// Staff: "/tp" lists every place the GPS knows, "/tp muelle" goes straight there.
class Teleport final : public Feature, public PlayerTextEventHandler {
public:
    Teleport(PlayerTasks& tasks, rp::infrastructure::AdminGateway& admin, Dialogs& dialogs, Gps& gps);
    void attach() override;
    void detach() override;
    bool onPlayerCommandText(IPlayer& player, StringView message) override;
private:
    /// Moves only once the backend allows it, which also records it.
    void go(rp::core::SessionTicket ticket, const Place& place);

    PlayerTasks& tasks_;
    rp::infrastructure::AdminGateway& admin_;
    Dialogs& dialogs_;
    Gps& gps_;
};

}  // namespace rp::features
