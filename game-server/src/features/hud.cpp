#include "features/hud.hpp"

#include "core/player_session.hpp"
#include "features/draw.hpp"
#include "features/player_tasks.hpp"
#include "features/world_time.hpp"

namespace rp::features {

void Hud::notice(IPlayer& player, const std::string& text, std::chrono::milliseconds lasting) {
    namespace theme = rp::domain::theme;
    auto* draws = queryExtension<IPlayerTextDrawData>(player);
    if (!draws) return;
    Screen& screen = screens_[player.getID()];
    screen.noticeUntil = Time::now() + lasting;
    clear(*draws, screen.notice);
    const Rect at = rp::domain::screen::kNotice;
    screen.notice = {draw::box(*draws, {at.x, at.y, at.w, at.h - 2.0f}, theme::kPanel),
                     draw::box(*draws, {at.x, at.y + at.h - 2.0f, at.w, 2.0f}, theme::kGold),
                     draw::text(*draws, {at.x + at.w / 2.0f, at.y + 4.5f}, theme::fit(text, 40), 1.15f, theme::kText,
                                TextDrawAlignment_Center)};
}

void Hud::onTick(TimePoint now) {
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

void Hud::onLeave(IPlayer& player, const rp::core::PlayerSession&) {
    screens_.erase(player.getID());  // the client drops its text draws with it
}

void Hud::clear(IPlayerTextDrawData& draws, std::vector<int>& ids) {
    for (int id : ids) {
        if (id >= 0) draws.release(id);
    }
    ids.clear();
}

void Hud::refresh(IPlayer& player) {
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

void Hud::paintClock(IPlayerTextDrawData& draws, Screen& screen) {
    if (screen.clock >= 0) draws.release(screen.clock);
    screen.clockShown = clock_;
    screen.clock = draw::text(draws, {404.0f, screen.top + 3.0f}, clock_, 0.8f, rp::domain::theme::kMuted,
                              TextDrawAlignment_Right);
}

}  // namespace rp::features
