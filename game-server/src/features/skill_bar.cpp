#include "features/skill_bar.hpp"

#include "core/player_session.hpp"
#include "features/draw.hpp"

namespace rp::features {

bool SkillBar::start(IPlayer& player, rp::domain::SkillParams params, std::uint32_t seed, Done done) {
    if (active(player)) return false;
    auto* draws = queryExtension<IPlayerTextDrawData>(player);
    if (!draws) return false;
    Run run{rp::domain::Skill(params, seed), std::move(done), Time::now(), {}};
    run.ids = paint(*draws);
    if (run.ids.front() < 0) {
        remove(*draws, run.ids);
        return false;
    }
    held_[player.getID()] = (player.getKeyData().keys & Key::SPRINT) != 0;
    runs_.emplace(player.getID(), std::move(run));
    return true;
}

void SkillBar::cancel(IPlayer& player) {
    const auto it = runs_.find(player.getID());
    if (it == runs_.end()) return;
    if (auto* draws = queryExtension<IPlayerTextDrawData>(player)) remove(*draws, it->second.ids);
    runs_.erase(it);
    held_.erase(player.getID());
}

void SkillBar::onTick(TimePoint now) {
    for (auto it = runs_.begin(); it != runs_.end();) {
        IPlayer* player = tasks_.core.getPlayers().get(it->first);
        if (!player) {
            it = runs_.erase(it);
            continue;
        }
        Run& run = it->second;
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now - run.last).count();
        if (ms < kFrameMs) {
            ++it;
            continue;
        }
        run.last = now;
        run.skill.advance(static_cast<int>(ms), held_[it->first]);
        auto* draws = queryExtension<IPlayerTextDrawData>(*player);
        if (!run.skill.over() && draws) {
            move(*draws, run);
            ++it;
            continue;
        }
        // Over (or the screen is gone): clean first, then answer once.
        const Outcome outcome{run.skill.state() == rp::domain::Skill::State::Won, run.skill.elapsedMs()};
        Done done = std::move(run.done);
        if (draws) remove(*draws, run.ids);
        held_.erase(it->first);
        it = runs_.erase(it);
        if (done) done(*player, outcome);
    }
}

void SkillBar::onLeave(IPlayer& player, const rp::core::PlayerSession&) {
    runs_.erase(player.getID());  // the client drops its text draws with it
    held_.erase(player.getID());
}

void SkillBar::onPlayerKeyStateChange(IPlayer& player, uint32_t newKeys, uint32_t) {
    if (active(player)) held_[player.getID()] = (newKeys & Key::SPRINT) != 0;
}

SkillBar::Rect SkillBar::barArea() {
    const Rect a = rp::domain::screen::kSkill;
    return {a.x + 36.0f, a.y, 20.0f, a.h - 14.0f};
}

SkillBar::Rect SkillBar::progressArea() {
    const Rect a = rp::domain::screen::kSkill;
    return {a.x + 12.0f, a.y, 8.0f, a.h - 14.0f};
}

std::vector<int> SkillBar::paint(IPlayerTextDrawData& draws) {
    namespace theme = rp::domain::theme;
    const Rect bar = barArea(), prog = progressArea();
    const Rect all = rp::domain::screen::kSkill;
    std::vector<int> ids(6, -1);
    ids[Frame] = draw::box(draws, {bar.x - kPad, bar.y - kPad, bar.w + 2 * kPad, bar.h + 2 * kPad}, theme::kPanel);
    ids[Zone] = draw::box(draws, {bar.x, bar.y, bar.w, 1.0f}, theme::kGood);
    ids[Marker] = draw::box(draws, {bar.x - 2.0f, bar.y, bar.w + 4.0f, 3.0f}, theme::kGold);
    ids[Back] = draw::box(draws, prog, theme::kCard);
    ids[Fill] = draw::box(draws, {prog.x, prog.y + prog.h, prog.w, 0.0f}, theme::kGold);
    ids[Label] = draw::text(draws, {all.x + all.w / 2.0f, all.y + all.h - 12.0f}, "ESPACIO", 0.9f, theme::kText,
                            TextDrawAlignment_Center);
    return ids;
}

void SkillBar::remove(IPlayerTextDrawData& draws, std::vector<int>& ids) {
    for (int id : ids) {
        if (id >= 0) draws.release(id);
    }
    ids.clear();
}

void SkillBar::place(IPlayerTextDrawData& draws, int id, Rect at) {
    if (id < 0) return;
    if (auto* d = draws.get(id)) {
        d->setPosition({at.x, at.y}).setTextSize({at.w, at.h});
        d->restream();
    }
}

void SkillBar::move(IPlayerTextDrawData& draws, Run& run) {
    const Rect bar = barArea(), prog = progressArea();
    const auto& s = run.skill;
    const auto y = [&](float p) { return bar.y + bar.h * (1.0f - p); };
    place(draws, run.ids[Zone], {bar.x, y(s.zoneHigh()), bar.w, bar.h * (s.zoneHigh() - s.zoneLow())});
    place(draws, run.ids[Marker], {bar.x - 2.0f, y(s.marker()) - 1.5f, bar.w + 4.0f, 3.0f});
    const float filled = prog.h * s.progress();
    place(draws, run.ids[Fill], {prog.x, prog.y + prog.h - filled, prog.w, filled});
}

}  // namespace rp::features
