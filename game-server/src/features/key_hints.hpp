#pragma once

#include <sdk.hpp>

#include <Server/Components/TextDraws/textdraws.hpp>

#include <chrono>
#include <string>
#include <unordered_map>
#include <vector>

#include "domain/key_hint.hpp"
#include "domain/theme.hpp"
#include "features/draw.hpp"
#include "features/feature.hpp"
#include "features/interaction.hpp"
#include "features/panels.hpp"
#include "features/player_tasks.hpp"

namespace rp::features {

/// A small line above the notices: "Y  Repartir un paquete", when there is
/// something of this place to do. What the Y menu would offer, minus what is
/// offered everywhere. Repainted only when it changes; not shown driving or with a window open.
class KeyHints final : public Feature {
public:
    KeyHints(PlayerTasks& tasks, Interaction& interaction, Panels& panels)
        : tasks_(tasks), interaction_(interaction), panels_(panels) {}

    void onTick(TimePoint now) override {
        if (now - last_ < std::chrono::seconds(1)) return;
        last_ = now;
        for (IPlayer* player : tasks_.core.getPlayers().players()) {
            const auto ticket = tasks_.inWorld(player->getID());
            if (!ticket) continue;
            update(*player, *ticket);
        }
    }

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override {
        shown_.erase(player.getID());  // the client drops its text draws with it
    }

private:
    // Above the notice (y 366) and the zone column (from y 382 down), clear of both.
    static constexpr float kTop = 346.0f;

    struct Shown {
        std::string text;
        std::vector<int> ids;
    };

    void update(IPlayer& player, rp::core::SessionTicket ticket) {
        std::string wanted;
        if (player.getState() == PlayerState_OnFoot && !panels_.isOpen(player)) {
            std::vector<std::string> labels;
            for (const auto& option : interaction_.optionsFor(player, ticket)) {
                if (!option.general) labels.push_back(option.label);
            }
            wanted = rp::domain::keyHint(labels);
        }
        Shown& now = shown_[player.getID()];
        if (wanted == now.text) return;
        auto* draws = queryExtension<IPlayerTextDrawData>(player);
        if (!draws) return;
        for (int id : now.ids) {
            if (id >= 0) draws->release(id);
        }
        now.ids.clear();
        now.text = wanted;
        if (wanted.empty()) return;
        namespace theme = rp::domain::theme;
        now.ids = {draw::box(*draws, {220.0f, kTop, 200.0f, 16.0f}, theme::kPanel),
                   draw::text(*draws, {226.0f, kTop + 3.5f}, "Y", 1.0f, theme::kGold),
                   draw::text(*draws, {240.0f, kTop + 3.5f}, wanted, 1.0f, theme::kText)};
    }

    PlayerTasks& tasks_;
    Interaction& interaction_;
    Panels& panels_;
    std::unordered_map<int, Shown> shown_;
    TimePoint last_{};
};

}  // namespace rp::features
