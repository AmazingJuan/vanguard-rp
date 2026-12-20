#pragma once

#include <sdk.hpp>

#include <algorithm>
#include <string>
#include <vector>

#include "board/board.pb.h"
#include "common/types.pb.h"
#include "core/session_registry.hpp"
#include "domain/board_text.hpp"
#include "domain/layout.hpp"
#include "domain/theme.hpp"
#include "features/feature.hpp"
#include "features/panels.hpp"

namespace rp::infrastructure {
class BoardGateway;
}

namespace rp::features {

class Gps;
class PersonalWindow;
class PlayerTasks;
class Work;

namespace theme = rp::domain::theme;

/// "What do I do now?": level and streak, the day's three errands with who asks
/// for them, what is worth doing now and the city's goal of the week. Choosing an
/// errand or a proposal marks it on the radar. On a route, that takes the place of the proposals. It only draws its own window: the
/// lines of the HUD belong to the guide and to the GPS.
class Board final : public Feature, public PlayerTextEventHandler {
public:
    Board(PlayerTasks& tasks, rp::infrastructure::BoardGateway& board, PersonalWindow& personal, Gps& gps,
          Work& work);
    void attach() override;
    void detach() override;
    bool onPlayerCommandText(IPlayer& player, StringView message) override;

private:
    using Rect = rp::domain::Rect;

    void open(IPlayer& player, rp::core::SessionTicket ticket);
    void mark(IPlayer& player, const std::string& name, const rp::common::Vector3& at);
    void claim(IPlayer& player, rp::core::SessionTicket ticket);

    /// A thin bar: `percent` of `w`, never less than a pixel when there is something.
    static void bar(Panels::Canvas& canvas, float x, float y, float w, int percent, std::uint32_t colour);
    void show(IPlayer& player, const rp::board::BoardResponse& board);

    PlayerTasks& tasks_;
    rp::infrastructure::BoardGateway& board_;
    PersonalWindow& personal_;
    Gps& gps_;
    Work& work_;
};

}  // namespace rp::features
