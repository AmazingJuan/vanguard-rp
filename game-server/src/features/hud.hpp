#pragma once

#include <sdk.hpp>

#include <Server/Components/TextDraws/textdraws.hpp>

#include <chrono>
#include <string>
#include <unordered_map>
#include <vector>

#include "domain/layout.hpp"
#include "domain/theme.hpp"
#include "domain/world_clock.hpp"
#include "domain/zones.hpp"
#include "features/feature.hpp"

namespace rp::core {
class PlayerSession;
}

namespace rp::features {

class PlayerTasks;

using rp::domain::Rect;

/// What is always on screen (brand, where you are and the city's hour) and short
/// notices that fade away. The money counter is the game's own.
class Hud final : public Feature {
public:
    explicit Hud(PlayerTasks& tasks) : tasks_(tasks) {}

    /// What someone is meant to do next, under the zone. Empty to remove it.
    void objective(IPlayer& player, const std::string& text) { screens_[player.getID()].objective = text; }

    /// A second line by the zone, for whoever is guiding the player. Empty to remove it.
    void guide(IPlayer& player, const std::string& text) { screens_[player.getID()].guide = text; }

    /// A third line, for what someone is using (the fuel of a vehicle). Empty to remove it.
    void status(IPlayer& player, const std::string& text) { screens_[player.getID()].status = text; }

    static constexpr std::chrono::milliseconds kNoticeTime{4000};

    /// A short notice in the middle of the lower half of the screen, until it runs out or another comes.
    void notice(IPlayer& player, const std::string& text, std::chrono::milliseconds lasting = kNoticeTime);
    void onTick(TimePoint now) override;
    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override;

private:
    static constexpr std::chrono::milliseconds kRefresh{1000};

    struct Screen {
        std::vector<int> place;
        std::vector<int> notice;
        int clock = -1;
        float top = 0.0f;  // of the column, where the clock hangs
        std::string clockShown;
        std::string shown;
        std::string guide;
        std::string status;
        std::string objective;
        TimePoint noticeUntil{};
    };

    static void clear(IPlayerTextDrawData& draws, std::vector<int>& ids);

    /// Brand, zone and guide in one column at the bottom centre, clear of the
    /// radar and the chat. Repainted only when what it says changes.
    void refresh(IPlayer& player);

    /// The hour of the city, in the corner of the column; it changes every few seconds
    /// and only this draw is made again.
    void paintClock(IPlayerTextDrawData& draws, Screen& screen);

    PlayerTasks& tasks_;
    std::unordered_map<int, Screen> screens_;
    std::string clock_ = "00:00";
    TimePoint lastRefresh_{};
};

}  // namespace rp::features
