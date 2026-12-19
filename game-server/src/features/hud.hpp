#pragma once

#include <sdk.hpp>

#include <Server/Components/TextDraws/textdraws.hpp>

#include <chrono>
#include <string>
#include <unordered_map>
#include <vector>

#include "domain/theme.hpp"
#include "domain/zones.hpp"
#include "features/draw.hpp"
#include "features/feature.hpp"
#include "features/player_tasks.hpp"

namespace rp::features {

/// What is always on screen (brand and where you are) and short notices that
/// fade away. The money counter is the game's own.
class Hud final : public Feature {
public:
    explicit Hud(PlayerTasks& tasks) : tasks_(tasks) {}

    /// A second line by the zone, for whoever is guiding the player. Empty to remove it.
    void guide(IPlayer& player, const std::string& text) { screens_[player.getID()].guide = text; }

    /// A short notice in the middle of the lower half of the screen.
    void notice(IPlayer& player, const std::string& text) {
        namespace theme = rp::domain::theme;
        auto* draws = queryExtension<IPlayerTextDrawData>(player);
        if (!draws) return;
        Screen& screen = screens_[player.getID()];
        screen.noticeUntil = Time::now() + kNoticeTime;
        clear(*draws, screen.notice);
        screen.notice = {draw::box(*draws, {200.0f, 366.0f, 240.0f, 20.0f}, theme::kPanel),
                         draw::box(*draws, {200.0f, 386.0f, 240.0f, 2.0f}, theme::kGold),
                         draw::text(*draws, {320.0f, 370.5f}, theme::fit(text, 44), 1.15f, theme::kText,
                                    TextDrawAlignment_Center)};
    }

    void onTick(TimePoint now) override {
        for (auto& [id, screen] : screens_) {
            if (screen.notice.empty() || now < screen.noticeUntil) continue;
            IPlayer* player = tasks_.core.getPlayers().get(id);
            if (!player) continue;
            if (auto* draws = queryExtension<IPlayerTextDrawData>(*player)) clear(*draws, screen.notice);
        }
        if (now - lastRefresh_ < kRefresh) return;
        lastRefresh_ = now;
        for (IPlayer* player : tasks_.core.getPlayers().players()) {
            if (tasks_.inWorld(player->getID())) refresh(*player);
        }
    }

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override {
        screens_.erase(player.getID());  // the client drops its text draws with it
    }

private:
    static constexpr std::chrono::seconds kNoticeTime{4};
    static constexpr std::chrono::milliseconds kRefresh{1000};

    struct Screen {
        std::vector<int> place;
        std::vector<int> notice;
        std::string shown;
        std::string guide;
        TimePoint noticeUntil{};
    };

    static void clear(IPlayerTextDrawData& draws, std::vector<int>& ids) {
        for (int id : ids) {
            if (id >= 0) draws.release(id);
        }
        ids.clear();
    }

    /// Brand, zone and guide in one column at the bottom centre, clear of the
    /// radar and the chat. Repainted only when what it says changes.
    void refresh(IPlayer& player) {
        namespace theme = rp::domain::theme;
        auto* draws = queryExtension<IPlayerTextDrawData>(player);
        if (!draws) return;
        Screen& screen = screens_[player.getID()];
        const Vector3 at = player.getPosition();
        const std::string zone(player.getInterior() ? "Interior" : rp::domain::zoneName(at.x, at.y));
        const std::string says = zone + "\n" + screen.guide;
        if (says == screen.shown && !screen.place.empty()) return;
        screen.shown = says;
        clear(*draws, screen.place);
        const bool guiding = !screen.guide.empty();
        const float top = guiding ? 406.0f : 418.0f;
        screen.place = {
            draw::box(*draws, {230.0f, top, 180.0f, guiding ? 36.0f : 24.0f}, theme::kPanel),
            draw::box(*draws, {230.0f, top, 180.0f, 2.0f}, theme::kGold),
            draw::text(*draws, {320.0f, top + 3.0f}, "VANGUARD RP", 0.8f, theme::kGold, TextDrawAlignment_Center),
            draw::text(*draws, {320.0f, top + 12.0f}, theme::fit(zone, 32), 1.0f, theme::kText,
                       TextDrawAlignment_Center)};
        if (guiding) {
            screen.place.push_back(draw::text(*draws, {320.0f, top + 24.0f}, theme::fit(screen.guide, 36), 0.95f,
                                              theme::kMuted, TextDrawAlignment_Center));
        }
    }

    PlayerTasks& tasks_;
    std::unordered_map<int, Screen> screens_;
    TimePoint lastRefresh_{};
};

}  // namespace rp::features
