#pragma once

#include <sdk.hpp>

#include <chrono>
#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "domain/theme.hpp"
#include "features/draw.hpp"
#include "features/feature.hpp"
#include "features/player_tasks.hpp"

namespace rp::features {

using Click = std::function<void(IPlayer&, rp::core::SessionTicket)>;

/// Clickable windows drawn on screen. A person has one open at a time.
class Panels final : public Feature, public TextDrawEventHandler, public PlayerDamageEventHandler {
public:
    using Rect = rp::domain::Rect;

    /// What a window is painted with. Anything with a click becomes a button.
    class Canvas {
    public:
        Canvas(IPlayerTextDrawData& draws, std::vector<int>& ids, std::unordered_map<int, Click>& clicks)
            : draws_(draws), ids_(ids), clicks_(clicks) {}

        void box(Rect at, std::uint32_t colour, Click click = {}) {
            keep(draw::box(draws_, at, colour, static_cast<bool>(click)), std::move(click));
        }

        void text(Vector2 at, const std::string& utf8, float size, std::uint32_t colour,
                  TextDrawAlignmentTypes alignment = TextDrawAlignment_Left) {
            keep(draw::text(draws_, at, utf8, size, colour, alignment), {});
        }

        void model(Rect at, int modelId, std::uint32_t background, Click click = {}) {
            keep(draw::model(draws_, at, modelId, background, static_cast<bool>(click)), std::move(click));
        }

        /// The frame every window shares: dark body, gold title bar and a close button.
        void window(Rect at, const std::string& title, Click close) {
            namespace theme = rp::domain::theme;
            box(at, theme::kPanel);
            box({at.x, at.y, at.w, 20.0f}, theme::kGold);
            text({at.x + 8.0f, at.y + 4.0f}, title, 1.2f, theme::kPanel);
            box({at.x + at.w - 20.0f, at.y + 3.0f, 16.0f, 14.0f}, theme::kPanel, std::move(close));
            text({at.x + at.w - 12.0f, at.y + 4.5f}, "X", 1.0f, theme::kText, TextDrawAlignment_Center);
        }

        void button(Rect at, const std::string& label, std::uint32_t background, std::uint32_t colour, Click click) {
            box(at, background, std::move(click));
            text({at.x + at.w / 2.0f, at.y + (at.h - 10.0f) / 2.0f}, label, 1.05f, colour, TextDrawAlignment_Center);
        }

    private:
        void keep(int id, Click click) {
            if (id < 0) return;
            ids_.push_back(id);
            if (click) clicks_[id] = std::move(click);
        }

        IPlayerTextDrawData& draws_;
        std::vector<int>& ids_;
        std::unordered_map<int, Click>& clicks_;
    };

    Panels(PlayerTasks& tasks, ITextDrawsComponent*& component) : tasks_(tasks), component_(component) {}

    void attach() override {
        if (component_) component_->getEventDispatcher().addEventHandler(this);
        tasks_.core.getPlayers().getPlayerDamageDispatcher().addEventHandler(this);
    }

    void detach() override {
        if (component_) component_->getEventDispatcher().removeEventHandler(this);
        tasks_.core.getPlayers().getPlayerDamageDispatcher().removeEventHandler(this);
    }

    /// Nobody shops from the floor.
    void onPlayerDeath(IPlayer& player, IPlayer*, int) override { close(player); }

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override {
        open_.erase(player.getID());
        closedAt_.erase(player.getID());
    }

    /// Replaces whatever was open and shows the mouse.
    void show(IPlayer& player, const std::function<void(Canvas&)>& paint) {
        auto* draws = queryExtension<IPlayerTextDrawData>(player);
        const auto ticket = tasks_.inWorld(player.getID());
        if (!draws || !ticket) return;
        erase(player);
        Window& window = open_[player.getID()];
        window.ticket = *ticket;
        Canvas canvas(*draws, window.ids, window.clicks);
        paint(canvas);
        draws->beginSelection(draw::rgba(rp::domain::theme::kGold));
    }

    bool isOpen(IPlayer& player) const { return open_.count(player.getID()) > 0; }

    void close(IPlayer& player) {
        if (!erase(player)) return;
        closedAt_[player.getID()] = Time::now();
        if (auto* draws = queryExtension<IPlayerTextDrawData>(player)) draws->endSelection();
    }

    void onPlayerClickPlayerTextDraw(IPlayer& player, IPlayerTextDraw& clicked) override {
        const auto it = open_.find(player.getID());
        if (it == open_.end() || !tasks_.sessions.find(it->second.ticket)) return;
        const auto button = it->second.clicks.find(clicked.getID());
        if (button == it->second.clicks.end()) return;
        // Copies: what the button does may replace this window.
        const Click click = button->second;
        const auto ticket = it->second.ticket;
        click(player, ticket);
    }

    /// Escape. The client also reports it right after we hide the mouse ourselves.
    bool onPlayerCancelTextDrawSelection(IPlayer& player) override {
        const auto it = closedAt_.find(player.getID());
        if (it != closedAt_.end() && Time::now() - it->second < std::chrono::milliseconds(700)) return true;
        erase(player);
        return true;
    }

private:
    struct Window {
        rp::core::SessionTicket ticket{};
        std::vector<int> ids;
        std::unordered_map<int, Click> clicks;
    };

    bool erase(IPlayer& player) {
        const auto it = open_.find(player.getID());
        if (it == open_.end()) return false;
        if (auto* draws = queryExtension<IPlayerTextDrawData>(player)) {
            for (int id : it->second.ids) draws->release(id);
        }
        open_.erase(it);
        return true;
    }

    PlayerTasks& tasks_;
    ITextDrawsComponent*& component_;
    std::unordered_map<int, Window> open_;
    std::unordered_map<int, TimePoint> closedAt_;
};

}  // namespace rp::features
