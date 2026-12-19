#pragma once

#include <sdk.hpp>

#include <Server/Components/TextDraws/textdraws.hpp>

#include <chrono>
#include <functional>
#include <unordered_map>
#include <utility>
#include <vector>

#include "domain/layout.hpp"
#include "domain/skill.hpp"
#include "domain/theme.hpp"
#include "features/feature.hpp"
#include "features/player_tasks.hpp"

namespace rp::core {
class PlayerSession;
}

namespace rp::features {

/// A skill test drawn as a vertical bar: hold SPACE to raise the marker, keep it inside the
/// zone until the progress fills. Knows nothing of what it is used for; the caller gets
/// exactly one answer per `start`, unless it calls `cancel` first (then it gets none).
class SkillBar final : public Feature, public PlayerChangeEventHandler {
public:
    struct Outcome {
        bool won;
        int durationMs;
    };
    using Done = std::function<void(IPlayer&, Outcome)>;

    explicit SkillBar(PlayerTasks& tasks) : tasks_(tasks) {}

    void attach() override { tasks_.core.getPlayers().getPlayerChangeDispatcher().addEventHandler(this); }
    void detach() override { tasks_.core.getPlayers().getPlayerChangeDispatcher().removeEventHandler(this); }

    bool active(IPlayer& player) const { return runs_.count(player.getID()) > 0; }

    /// False when there is already one running or the screen cannot take it.
    bool start(IPlayer& player, rp::domain::SkillParams params, std::uint32_t seed, Done done);

    /// Takes the bar away without an answer: the caller already knows how it ended.
    void cancel(IPlayer& player);
    void onTick(TimePoint now) override;
    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override;
    void onPlayerKeyStateChange(IPlayer& player, uint32_t newKeys, uint32_t) override;

private:
    using Rect = rp::domain::Rect;

    static constexpr int kFrameMs = 40;
    static constexpr float kPad = 3.0f;

    struct Run {
        rp::domain::Skill skill;
        Done done;
        TimePoint last;
        std::vector<int> ids;  // frame, zone, marker, progress back, progress fill, label
    };

    enum Part { Frame, Zone, Marker, Back, Fill, Label };

    static Rect barArea();
    static Rect progressArea();
    static std::vector<int> paint(IPlayerTextDrawData& draws);
    static void remove(IPlayerTextDrawData& draws, std::vector<int>& ids);
    static void place(IPlayerTextDrawData& draws, int id, Rect at);
    static void move(IPlayerTextDrawData& draws, Run& run);

    PlayerTasks& tasks_;
    std::unordered_map<int, Run> runs_;
    std::unordered_map<int, bool> held_;
};

}  // namespace rp::features
