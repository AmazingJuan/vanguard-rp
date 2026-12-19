#pragma once

#include <sdk.hpp>

#include <Server/Components/Actors/actors.hpp>
#include <Server/Components/TextLabels/textlabels.hpp>

#include <chrono>
#include <cmath>
#include <string>
#include <vector>

#include "board/board.pb.h"
#include "core/session_registry.hpp"
#include "domain/board_text.hpp"
#include "domain/layout.hpp"
#include "domain/text_encoding.hpp"
#include "domain/theme.hpp"
#include "features/feature.hpp"

namespace rp::infrastructure {
class BoardGateway;
}

namespace rp::features {

class Gps;
class Interaction;
class Panels;
class PlayerTasks;

using rp::domain::Rect;

/// The neighbours who ask for errands, standing where the backend says. The game
/// only places them and carries their words: what they say and ask is decided
/// there. They are not hurt and do not move.
class Townsfolk final : public Feature {
public:
    Townsfolk(PlayerTasks& tasks, rp::infrastructure::BoardGateway& board, IActorsComponent*& actors,
              ITextLabelsComponent*& labels, Interaction& interaction, Gps& gps, Panels& panels);
    void attach() override;
    void onTick(TimePoint now) override;

    void detach() override { remove(); }

private:
    struct Person {
        std::string id;
        std::string name;
        Vector3 at;
        std::string library, move;
        int actor = 0;
        int label = -1;
    };

    void place(const rp::board::NeighboursResponse& list);
    static void pose(IActor& actor, const Person& who);
    void remove();
    void talk(IPlayer& player, rp::core::SessionTicket ticket, const std::string& id);

    /// The conversation: the greeting first and, after "Seguir", what they ask or say of the errand.
    void converse(IPlayer& player, const rp::board::TalkResponse& said, int page);

    PlayerTasks& tasks_;
    rp::infrastructure::BoardGateway& board_;
    IActorsComponent*& actors_;
    ITextLabelsComponent*& labels_;
    Interaction& interaction_;
    Gps& gps_;
    Panels& panels_;
    std::vector<Person> people_;
    float reach_ = 2.0f;
    bool loaded_ = false;
    TimePoint nextLoad_{};
    TimePoint nextPose_{};
};

}  // namespace rp::features
