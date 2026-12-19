#pragma once

#include <sdk.hpp>

#include <Server/Components/TextDraws/textdraws.hpp>

#include <chrono>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "domain/key_hint.hpp"
#include "domain/theme.hpp"
#include "features/draw.hpp"
#include "features/feature.hpp"
#include "features/interaction.hpp"
#include "features/dialogs.hpp"
#include "features/player_tasks.hpp"

namespace rp::features {

/// A small line above the notices: "Y  Repartir un paquete", naming what a tap of Y
/// does here (the same ranking runs it), with "mantén: más" when holding Y offers more
/// of this place. Repainted only when it changes; not shown driving or with a window open.
/// The ranking runs again only when the person moved or changed state, or once a second.
class KeyHints final : public Feature {
public:
    KeyHints(PlayerTasks& tasks, Interaction& interaction, Dialogs& dialogs)
        : tasks_(tasks), interaction_(interaction), dialogs_(dialogs) {}

    void onTick(TimePoint now) override {
        if (now - last_ < std::chrono::milliseconds(250)) return;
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
    static constexpr float kTop = rp::domain::screen::kHint.y;

    struct Shown {
        std::string text;
        bool more = false;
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
        bool more = false;
        if (player.getState() == PlayerState_OnFoot && !dialog) {
            const auto tap = interaction_.tapFor(player, ticket);
            more = tap.more;
            wanted = rp::domain::keyHint(tap.label, more);
        }
        if (wanted == now.text && more == now.more) return;
        auto* draws = queryExtension<IPlayerTextDrawData>(player);
        if (!draws) return;
        for (int id : now.ids) {
            if (id >= 0) draws->release(id);
        }
        now.ids.clear();
        now.text = wanted;
        now.more = more;
        if (wanted.empty()) return;
        namespace theme = rp::domain::theme;
        now.ids = {draw::box(*draws, rp::domain::screen::kHint, theme::kPanel),
                   draw::text(*draws, {226.0f, kTop + 3.5f}, "Y", 1.0f, theme::kGold),
                   draw::text(*draws, {240.0f, kTop + 3.5f}, wanted, 1.0f, theme::kText)};
        if (more) {
            now.ids.push_back(draw::text(*draws, {rp::domain::screen::kHint.x + rp::domain::kHintMoreOffset, kTop + 5.0f},
                                         rp::domain::kHintMore, rp::domain::kHintMoreSize, theme::kMuted));
        }
    }

    PlayerTasks& tasks_;
    Interaction& interaction_;
    Dialogs& dialogs_;
    std::unordered_map<int, Shown> shown_;
    TimePoint last_{};
};

}  // namespace rp::features
