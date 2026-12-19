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
#include "features/feature.hpp"

namespace rp::core {
class PlayerSession;
}

namespace rp::features {

class Gps;
class PlayerTasks;

namespace layout = rp::domain::screen;

/// What the backend says an action set in motion, painted at the right of the
/// screen under the game's own counters: up to three cards that slide in, the
/// experience bar and the change in money next to the counter. Only what changes
/// is painted again, and everything is released when it times out, on death and
/// on leaving.
class Feed final : public Feature {
public:
    Feed(PlayerTasks& tasks, Gps& gps) : tasks_(tasks), gps_(gps) { instance_ = this; }
    ~Feed() override;

    /// Shows the news of a response. Without a feed it goes to the chat.
    static void announce(IPlayer& player, const rp::common::Progress& progress);
    void onTick(TimePoint) override;
    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override;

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

    static long long nowMillis();
    static void release(IPlayerTextDrawData& draws, std::vector<int>& ids);
    void wipe(IPlayerTextDrawData& draws, Screen& screen);
    void push(IPlayer& player, const rp::common::Progress& progress);
    void delta(IPlayer& player, Screen& screen, long long money, long long now);
    void advance(IPlayer& player, IPlayerTextDrawData& draws, Screen& screen, long long now);
    static std::vector<int> paintCard(IPlayerTextDrawData& draws, std::size_t slot, const Card& card, int step);

    /// The bar fills in four steps and stays a little; only the fill is made again.
    static void advanceBar(IPlayerTextDrawData& draws, Bar& bar, long long now);

    PlayerTasks& tasks_;
    Gps& gps_;
    std::unordered_map<int, Screen> screens_;
    long long lastTick_ = 0;
};

}  // namespace rp::features
