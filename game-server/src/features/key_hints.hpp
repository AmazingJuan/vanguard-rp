#pragma once

#include <sdk.hpp>

#include <Server/Components/TextDraws/textdraws.hpp>

#include <chrono>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "domain/key_hint.hpp"
#include "domain/theme.hpp"
#include "features/draw.hpp"
#include "features/feature.hpp"
#include "features/interaction.hpp"
#include "features/dialogs.hpp"
#include "features/player_tasks.hpp"

namespace rp::features {

/// A small line above the notices: "F  Entrar a Casa", naming what F does here (the very option
/// the key runs, from Interaction::actionFor). Repainted only when it changes; not shown driving
/// or with a window open. The ranking runs again only when the person moved or changed state, or
/// once a second; but right after F acted, and as soon as a window closes or opens, at once.
class KeyHints final : public Feature {
public:
    KeyHints(PlayerTasks& tasks, Interaction& interaction, Dialogs& dialogs)
        : tasks_(tasks), interaction_(interaction), dialogs_(dialogs) {
        interaction_.onAction([this](IPlayer& player) { refresh(player); });
    }

    /// Looks again at the next tick, whatever the last look said.
    void refresh(IPlayer& player) {
        invalid_.insert(player.getID());
        shown_[player.getID()].looked.reset();
    }

    void onTick(TimePoint now) override {
        const bool full = now - last_ >= std::chrono::milliseconds(250);
        if (full) last_ = now;
        for (IPlayer* player : tasks_.core.getPlayers().players()) {
            const auto ticket = tasks_.inWorld(player->getID());
            if (!ticket) continue;
            if (!full && invalid_.erase(player->getID()) == 0) {
                // Between full looks, only a window opening or closing is worth one.
                const auto it = shown_.find(player->getID());
                if (it == shown_.end() || !it->second.looked || it->second.looked->dialog == dialogs_.isOpen(*player)) {
                    continue;
                }
            }
            invalid_.erase(player->getID());
            update(*player, *ticket);
        }
    }

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override {
        shown_.erase(player.getID());  // the client drops its text draws with it
        invalid_.erase(player.getID());
    }

private:
    static constexpr float kTop = rp::domain::screen::kHint.y;

    struct Shown {
        std::string text;
        std::vector<int> ids;
        std::optional<rp::domain::Look> looked;  // what the last ranking was made from
        TimePoint at{};
    };

    static rp::domain::Look lookOf(IPlayer& player, bool dialog) {
        const Vector3 at = player.getPosition();
        return {at.x, at.y, at.z, static_cast<int>(player.getInterior()), player.getVirtualWorld(),
                static_cast<int>(player.getState()), dialog};
    }

    void update(IPlayer& player, rp::core::SessionTicket ticket) {
        Shown& now = shown_[player.getID()];
        const bool dialog = dialogs_.isOpen(player);
        const rp::domain::Look look = lookOf(player, dialog);
        const auto since = std::chrono::duration_cast<std::chrono::milliseconds>(Time::now() - now.at).count();
        if (!rp::domain::needsLook(now.looked, look, since)) return;
        now.looked = look;
        now.at = Time::now();
        std::string wanted;
        if (player.getState() == PlayerState_OnFoot && !dialog) {
            if (const auto action = interaction_.actionFor(player, ticket)) wanted = rp::domain::keyHint(action->label);
        }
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
        now.ids = {draw::box(*draws, rp::domain::screen::kHint, theme::kPanel),
                   draw::text(*draws, {226.0f, kTop + 3.5f}, "F", 1.0f, theme::kGold),
                   draw::text(*draws, {240.0f, kTop + 3.5f}, wanted, 1.0f, theme::kText)};
    }

    PlayerTasks& tasks_;
    Interaction& interaction_;
    Dialogs& dialogs_;
    std::unordered_map<int, Shown> shown_;
    std::unordered_set<int> invalid_;
    TimePoint last_{};
};

}  // namespace rp::features
