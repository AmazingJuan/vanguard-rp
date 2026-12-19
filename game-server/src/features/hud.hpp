#pragma once

#include <sdk.hpp>

#include <Server/Components/TextDraws/textdraws.hpp>

#include <chrono>
#include <string>
#include <unordered_map>
#include <vector>

#include "domain/theme.hpp"
#include "domain/world_clock.hpp"
#include "domain/zones.hpp"
#include "features/draw.hpp"
#include "features/feature.hpp"
#include "features/player_tasks.hpp"
#include "features/world_time.hpp"

namespace rp::features {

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

    /// A short notice in the middle of the lower half of the screen.
    void notice(IPlayer& player, const std::string& text) {
        namespace theme = rp::domain::theme;
        auto* draws = queryExtension<IPlayerTextDrawData>(player);
        if (!draws) return;
        Screen& screen = screens_[player.getID()];
        screen.noticeUntil = Time::now() + kNoticeTime;
        clear(*draws, screen.notice);
        const Rect at = rp::domain::screen::kNotice;
        screen.notice = {draw::box(*draws, {at.x, at.y, at.w, at.h - 2.0f}, theme::kPanel),
                         draw::box(*draws, {at.x, at.y + at.h - 2.0f, at.w, 2.0f}, theme::kGold),
                         draw::text(*draws, {at.x + at.w / 2.0f, at.y + 4.5f}, theme::fit(text, 40), 1.15f, theme::kText,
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
        clock_ = rp::domain::clockText(rp::domain::gameTime(unixNow()));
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
        int clock = -1;
        float top = 0.0f;  // of the column, where the clock hangs
        std::string clockShown;
        std::string shown;
        std::string guide;
        std::string status;
        std::string objective;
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
        const std::string says = zone + "\n" + screen.objective + "\n" + screen.guide + "\n" + screen.status;
        if (says == screen.shown && !screen.place.empty()) {
            if (clock_ != screen.clockShown) paintClock(*draws, screen);
            return;
        }
        screen.shown = says;
        clear(*draws, screen.place);
        std::vector<const std::string*> extra;
        for (const std::string* line : {&screen.objective, &screen.guide, &screen.status}) {
            if (!line->empty()) extra.push_back(line);
        }
        const float height = 24.0f + 12.0f * static_cast<float>(extra.size());
        const float top = rp::domain::screen::kZone.y + rp::domain::screen::kZone.h - height;
        screen.place = {
            draw::box(*draws, {230.0f, top, 180.0f, height}, theme::kPanel),
            draw::box(*draws, {230.0f, top, 180.0f, 2.0f}, theme::kGold),
            draw::text(*draws, {320.0f, top + 3.0f}, "VANGUARD RP", 0.8f, theme::kGold, TextDrawAlignment_Center),
            draw::text(*draws, {320.0f, top + 12.0f}, theme::fit(zone, 32), 1.0f, theme::kText,
                       TextDrawAlignment_Center)};
        float y = top + 24.0f;
        for (const std::string* line : extra) {
            screen.place.push_back(draw::text(*draws, {320.0f, y}, theme::fit(*line, 36), 0.95f, theme::kMuted,
                                              TextDrawAlignment_Center));
            y += 12.0f;
        }
        screen.top = top;
        paintClock(*draws, screen);
    }

    /// The hour of the city, in the corner of the column; it changes every few seconds
    /// and only this draw is made again.
    void paintClock(IPlayerTextDrawData& draws, Screen& screen) {
        if (screen.clock >= 0) draws.release(screen.clock);
        screen.clockShown = clock_;
        screen.clock = draw::text(draws, {404.0f, screen.top + 3.0f}, clock_, 0.8f, rp::domain::theme::kMuted,
                                  TextDrawAlignment_Right);
    }

    PlayerTasks& tasks_;
    std::unordered_map<int, Screen> screens_;
    std::string clock_ = "00:00";
    TimePoint lastRefresh_{};
};

}  // namespace rp::features
