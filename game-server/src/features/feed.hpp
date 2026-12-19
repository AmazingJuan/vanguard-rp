#pragma once

#include <sdk.hpp>

#include <Server/Components/TextDraws/textdraws.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <string>
#include <unordered_map>
#include <vector>

#include "common/types.pb.h"
#include "domain/feed_model.hpp"
#include "domain/layout.hpp"
#include "domain/theme.hpp"
#include "features/draw.hpp"
#include "features/feature.hpp"
#include "features/gps.hpp"
#include "features/player_tasks.hpp"

namespace rp::features {

namespace layout = rp::domain::screen;

/// What the backend says an action set in motion, painted at the right of the
/// screen under the game's own counters: up to three cards that slide in, the
/// experience bar and the change in money next to the counter. Only what changes
/// is painted again, and everything is released when it times out, on death and
/// on leaving.
class Feed final : public Feature {
public:
    Feed(PlayerTasks& tasks, Gps& gps) : tasks_(tasks), gps_(gps) { instance_ = this; }
    ~Feed() override {
        if (instance_ == this) instance_ = nullptr;
    }

    /// Shows the news of a response. Without a feed it goes to the chat.
    static void announce(IPlayer& player, const rp::common::Progress& progress) {
        if (instance_) return instance_->push(player, progress);
        for (const auto& note : progress.notes()) {
            PlayerTasks::say(player, note.title() + ": " + note.text(), rp::domain::theme::kGold);
        }
    }

    void onTick(TimePoint) override {
        const long long ms = nowMillis();
        if (ms - lastTick_ < 30) return;
        lastTick_ = ms;
        for (auto it = screens_.begin(); it != screens_.end();) {
            IPlayer* player = tasks_.core.getPlayers().get(it->first);
            auto* draws = player ? queryExtension<IPlayerTextDrawData>(*player) : nullptr;
            if (!draws) {
                it = screens_.erase(it);
                continue;
            }
            if (player->getState() == PlayerState_Wasted) {
                wipe(*draws, it->second);
            } else {
                advance(*player, *draws, it->second, ms);
            }
            if (it->second.queue.idle() && it->second.bar.ids.empty() && it->second.delta < 0) {
                it = screens_.erase(it);
            } else {
                ++it;
            }
        }
    }

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override {
        screens_.erase(player.getID());  // the client drops its text draws with it
    }

private:
    using Card = rp::domain::Card;
    using NoteKind = rp::domain::NoteKind;
    static constexpr long long kBarMillis = 4500;
    static constexpr long long kDeltaMillis = 3500;

    struct Bar {
        std::vector<int> ids;
        int fromPercent = 0, toPercent = 0, level = 1, gained = 0;
        long long since = 0;
        int paintedStep = -1;
    };

    struct Screen {
        rp::domain::FeedQueue queue;
        std::array<std::vector<int>, layout::kMaxCards> cards;
        std::array<int, layout::kMaxCards> paintedStep{-1, -1, -1};
        Bar bar;
        int delta = -1;
        long long deltaUntil = 0;
    };

    static inline Feed* instance_ = nullptr;

    static long long nowMillis() {
        return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
            .count();
    }

    static void release(IPlayerTextDrawData& draws, std::vector<int>& ids) {
        for (int id : ids) {
            if (id >= 0) draws.release(id);
        }
        ids.clear();
    }

    void wipe(IPlayerTextDrawData& draws, Screen& screen) {
        for (auto& ids : screen.cards) release(draws, ids);
        release(draws, screen.bar.ids);
        if (screen.delta >= 0) draws.release(screen.delta);
        screen.delta = -1;
        screen.paintedStep = {-1, -1, -1};
        screen.queue.clear();
    }

    void push(IPlayer& player, const rp::common::Progress& progress) {
        if (!tasks_.inWorld(player.getID())) return;
        Screen& screen = screens_[player.getID()];
        const long long now = nowMillis();
        for (const auto& note : progress.notes()) {
            screen.queue.push({static_cast<NoteKind>(note.kind()), note.title(), note.text()});
            if (note.money() != 0) delta(player, screen, note.money(), now);
            // The radar mark of a step only if nothing else is being followed.
            if (note.has_mark() && !gps_.marked(player)) {
                const auto& at = note.mark();
                gps_.guideTo(player, {note.mark_name(), {at.x(), at.y(), at.z()}});
            }
        }
        if (progress.has_xp() && progress.xp().gained() > 0) {
            const auto& xp = progress.xp();
            if (auto* draws = queryExtension<IPlayerTextDrawData>(player)) release(*draws, screen.bar.ids);
            screen.bar = Bar{{}, xp.from_percent(), xp.to_percent(), xp.level(), xp.gained(), now, -1};
        }
    }

    void delta(IPlayer& player, Screen& screen, long long money, long long now) {
        auto* draws = queryExtension<IPlayerTextDrawData>(player);
        if (!draws) return;
        namespace theme = rp::domain::theme;
        if (screen.delta >= 0) draws->release(screen.delta);
        const std::string text = (money > 0 ? "+$" : "-$") + std::to_string(money > 0 ? money : -money);
        const auto at = layout::kMoneyDelta;
        screen.delta = draw::text(*draws, {at.x + at.w, at.y + 3.0f}, text, 1.0f,
                                  money > 0 ? theme::kGood : theme::kDanger, TextDrawAlignment_Right);
        screen.deltaUntil = now + kDeltaMillis;
    }

    void advance(IPlayer& player, IPlayerTextDrawData& draws, Screen& screen, long long now) {
        const bool changed = screen.queue.tick(now);
        const auto& shown = screen.queue.shown();
        if (changed) {
            for (auto& ids : screen.cards) release(draws, ids);
            screen.paintedStep = {-1, -1, -1};
            for (const auto& s : shown) {
                if (s.since == now) player.playSound(rp::domain::soundOf(s.card.kind), {0.0f, 0.0f, 0.0f});
            }
        }
        for (std::size_t slot = 0; slot < shown.size(); ++slot) {
            const int step = rp::domain::FeedQueue::stepOf(shown[slot], now);
            if (step == screen.paintedStep[slot]) continue;
            release(draws, screen.cards[slot]);
            screen.cards[slot] = paintCard(draws, slot, shown[slot].card, step);
            screen.paintedStep[slot] = step;
        }
        advanceBar(draws, screen.bar, now);
        if (screen.delta >= 0 && now >= screen.deltaUntil) {
            draws.release(screen.delta);
            screen.delta = -1;
        }
    }

    static std::vector<int> paintCard(IPlayerTextDrawData& draws, std::size_t slot, const Card& card, int step) {
        namespace theme = rp::domain::theme;
        const rp::domain::Rect at = layout::feedCard(slot, rp::domain::enterShift(step));
        const bool level = card.kind == NoteKind::Level;
        std::vector<int> ids{draw::box(draws, at, theme::kPanel),
                draw::box(draws, {at.x, at.y, 3.0f, at.h}, rp::domain::accentOf(card.kind)),
                draw::text(draws, {at.x + 9.0f, at.y + 3.0f}, theme::fit(card.title, rp::domain::kCardTitleChars),
                           rp::domain::kCardTitleSize, level ? theme::kGold : theme::kText)};
        // Two lines: what the card says is not cut while it fits in them.
        float y = at.y + 15.0f;
        for (const auto& line : rp::domain::cardLines(card.text)) {
            ids.push_back(draw::text(draws, {at.x + 9.0f, y}, line, rp::domain::kCardTextSize, theme::kMuted));
            y += 10.0f;
        }
        return ids;
    }

    /// The bar fills in four steps and stays a little; only the fill is made again.
    static void advanceBar(IPlayerTextDrawData& draws, Bar& bar, long long now) {
        namespace theme = rp::domain::theme;
        if (bar.since == 0) return;
        if (now - bar.since >= kBarMillis) {
            release(draws, bar.ids);
            bar = Bar{};
            return;
        }
        const int step = static_cast<int>(std::min<long long>(4, (now - bar.since) / rp::domain::kStepMillis));
        if (step == bar.paintedStep) return;
        const auto at = layout::kXpBar;
        const bool first = bar.ids.empty();
        if (first) {
            const std::string text = "Nivel " + std::to_string(bar.level) + "  +" + std::to_string(bar.gained);
            bar.ids = {draw::text(draws, {at.x, at.y}, text, 0.8f, theme::kMuted),
                       draw::box(draws, {at.x, at.y + 10.0f, at.w, 4.0f}, theme::kCard), -1};
        } else if (bar.ids.size() == 3 && bar.ids[2] >= 0) {
            draws.release(bar.ids[2]);
        }
        const float fill = std::max(1.0f, at.w * static_cast<float>(rp::domain::barFill(bar.fromPercent, bar.toPercent, step)) / 100.0f);
        bar.ids.resize(3);
        bar.ids[2] = draw::box(draws, {at.x, at.y + 10.0f, fill, 4.0f}, theme::kGold);
        bar.paintedStep = step;
    }

    PlayerTasks& tasks_;
    Gps& gps_;
    std::unordered_map<int, Screen> screens_;
    long long lastTick_ = 0;
};

}  // namespace rp::features
