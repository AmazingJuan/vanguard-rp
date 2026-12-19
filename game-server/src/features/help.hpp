#pragma once

#include <sdk.hpp>

#include <chrono>
#include <string>
#include <unordered_map>
#include <unordered_set>

#include "domain/board_text.hpp"
#include "domain/help.hpp"
#include "domain/layout.hpp"
#include "domain/theme.hpp"
#include "features/feature.hpp"

namespace rp::core {
class PlayerSession;
}

namespace rp::features {

class Doors;
class Gps;
class PersonalWindow;
class PlayerTasks;

/// /ayuda says what can be done where you are; /duda asks everyone.
class Help final : public Feature, public PlayerTextEventHandler {
public:
    Help(PlayerTasks& tasks, Doors& doors, Gps& gps, PersonalWindow& personal);
    void attach() override;
    void detach() override;
    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override;
    bool onPlayerCommandText(IPlayer& player, StringView message) override;

private:
    static constexpr std::chrono::seconds kBetweenQuestions{15};
    static constexpr float kNearPlace = 40.0f;

    /// The section: what can be done where you are, then the keys and commands.
    void help(IPlayer& player);
    rp::domain::Surroundings around(IPlayer& player);
    void ask(IPlayer& player, const std::string& text);
    void toggle(IPlayer& player);

    PlayerTasks& tasks_;
    Doors& doors_;
    Gps& gps_;
    PersonalWindow& personal_;
    std::unordered_map<int, TimePoint> asked_;
    std::unordered_set<int> muted_;
    std::string place_;  // keeps the name the surroundings point at
};

}  // namespace rp::features
