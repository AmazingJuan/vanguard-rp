#pragma once

#include <sdk.hpp>

#include <Server/Components/Dialogs/dialogs.hpp>

#include <chrono>
#include <functional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "domain/text_encoding.hpp"
#include "domain/theme.hpp"
#include "features/draw.hpp"
#include "features/feature.hpp"
#include "features/player_tasks.hpp"

namespace rp::features {

using Click = std::function<void(IPlayer&, rp::core::SessionTicket)>;

/// Windows with buttons drawn on screen. A person has one open at a time.
/// "/menus" switches to plain game dialogs, for whoever prefers the keyboard.
class Panels final : public Feature,
                     public TextDrawEventHandler,
                     public PlayerDamageEventHandler,
                     public PlayerDialogEventHandler,
                     public PlayerTextEventHandler {
public:
    using Rect = rp::domain::Rect;

    /// The plain version of a window: its title and one row per button.
    struct Plain {
        std::string title;
        std::vector<std::string> labels;
        std::vector<Click> clicks;
    };

    /// What a window is painted with. Anything with a click becomes a button,
    /// and in a plain window only the title, the heading and the buttons remain.
    class Canvas {
    public:
        Canvas(IPlayerTextDrawData* draws, std::vector<int>& ids, std::unordered_map<int, Click>& clicks, Plain& plain)
            : draws_(draws), ids_(ids), clicks_(clicks), plain_(plain) {}

        void box(Rect at, std::uint32_t colour, Click click = {}) {
            if (!draws_) return;
            // Asked before `click` is moved: arguments are evaluated in any order.
            const bool clickable = static_cast<bool>(click);
            const int id = draw::box(*draws_, at, colour, clickable);
            keep(id, std::move(click));
        }

        void text(Vector2 at, const std::string& utf8, float size, std::uint32_t colour,
                  TextDrawAlignmentTypes alignment = TextDrawAlignment_Left) {
            if (draws_) keep(draw::text(*draws_, at, utf8, size, colour, alignment), {});
        }

        /// The name of what is chosen.
        void heading(Vector2 at, const std::string& utf8, float size, std::uint32_t colour) {
            if (!draws_) plain_.title += " - " + utf8;
            text(at, utf8, size, colour);
        }

        void model(Rect at, int modelId, std::uint32_t background, const std::string& label, Click click,
                   float zoom = 1.0f, int colour = 1) {
            if (!draws_) return row(label, std::move(click));
            const bool clickable = static_cast<bool>(click);
            const int id = draw::model(*draws_, at, modelId, background, clickable, zoom, colour);
            keep(id, std::move(click));
        }

        /// The frame every window shares: dark body, gold title bar and a close button.
        void window(Rect at, const std::string& title, Click close) {
            namespace theme = rp::domain::theme;
            plain_.title = title;
            box(at, theme::kPanel);
            box({at.x, at.y, at.w, 20.0f}, theme::kGold);
            text({at.x + 8.0f, at.y + 4.0f}, title, 1.2f, theme::kPanel);
            box({at.x + at.w - 20.0f, at.y + 3.0f, 16.0f, 14.0f}, theme::kPanel, std::move(close));
            text({at.x + at.w - 12.0f, at.y + 4.5f}, "X", 1.0f, theme::kText, TextDrawAlignment_Center);
        }

        void button(Rect at, const std::string& label, std::uint32_t background, std::uint32_t colour, Click click) {
            if (!draws_) return row(label, std::move(click));
            box(at, background, std::move(click));
            text({at.x + at.w / 2.0f, at.y + (at.h - 10.0f) / 2.0f}, label, 1.05f, colour, TextDrawAlignment_Center);
        }

        /// A full-width button with its text on the left.
        void line(Rect at, const std::string& label, Click click) {
            namespace theme = rp::domain::theme;
            if (!draws_) return row(label, std::move(click));
            box(at, theme::kCard, std::move(click));
            box({at.x, at.y, 2.0f, at.h}, theme::kGold);
            text({at.x + 7.0f, at.y + 3.5f}, label, 1.0f, theme::kText);
        }

        /// Whether the window is painted (and not a list of rows).
        bool graphic() const { return draws_ != nullptr; }

        /// A row of the plain version only.
        void row(const std::string& label, Click click) {
            plain_.labels.push_back(label);
            plain_.clicks.push_back(std::move(click));
        }

    private:
        void keep(int id, Click click) {
            if (id < 0) return;
            ids_.push_back(id);
            if (click) clicks_[id] = std::move(click);
        }

        IPlayerTextDrawData* draws_;  // null for a plain window
        std::vector<int>& ids_;
        std::unordered_map<int, Click>& clicks_;
        Plain& plain_;
    };

    Panels(PlayerTasks& tasks, ITextDrawsComponent*& component, IDialogsComponent*& dialogs)
        : tasks_(tasks), component_(component), dialogs_(dialogs) {}

    void attach() override {
        if (component_) component_->getEventDispatcher().addEventHandler(this);
        tasks_.core.getPlayers().getPlayerDamageDispatcher().addEventHandler(this);
        tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
        if (dialogs_) dialogs_->getEventDispatcher().addEventHandler(this);
    }

    void detach() override {
        if (component_) component_->getEventDispatcher().removeEventHandler(this);
        tasks_.core.getPlayers().getPlayerDamageDispatcher().removeEventHandler(this);
        tasks_.core.getPlayers().getPlayerTextDispatcher().removeEventHandler(this);
        if (dialogs_) dialogs_->getEventDispatcher().removeEventHandler(this);
    }

    /// Nobody shops from the floor.
    void onPlayerDeath(IPlayer& player, IPlayer*, int) override { close(player); }

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override {
        open_.erase(player.getID());
        closedAt_.erase(player.getID());
        plain_.erase(player.getID());
    }

    /// Replaces whatever was open.
    void show(IPlayer& player, const std::function<void(Canvas&)>& paint) {
        const auto ticket = tasks_.inWorld(player.getID());
        if (!ticket) return;
        const bool graphic = !plain_.count(player.getID());
        auto* draws = graphic ? queryExtension<IPlayerTextDrawData>(player) : nullptr;
        if (graphic && !draws) return;
        erase(player);
        Window& window = open_[player.getID()];
        window.ticket = *ticket;
        window.serial = ++shown_;
        Canvas canvas(draws, window.ids, window.clicks, window.plain);
        paint(canvas);
        if (draws) draws->beginSelection(draw::rgba(rp::domain::theme::kGold));
        else showPlain(player, window.plain);
    }

    bool onPlayerCommandText(IPlayer& player, StringView message) override {
        if (std::string_view(message.data(), message.size()) != "/menus") return false;
        if (!tasks_.inWorld(player.getID())) return true;
        close(player);
        if (plain_.erase(player.getID())) {
            PlayerTasks::say(player, "Menús gráficos.");
        } else {
            plain_.insert(player.getID());
            PlayerTasks::say(player, "Menús clásicos. Escribe /menus para volver a los gráficos.");
        }
        return true;
    }

    void onDialogResponse(IPlayer& player, int dialogId, DialogResponse response, int listItem, StringView) override {
        const auto it = open_.find(player.getID());
        if (dialogId != kPlainDialog || it == open_.end() || !it->second.ids.empty()) return;
        Window& window = it->second;
        const auto item = static_cast<std::size_t>(listItem);
        if (response != DialogResponse_Left || listItem < 0 || item >= window.plain.clicks.size() ||
            !tasks_.sessions.find(window.ticket)) {
            open_.erase(it);
            return;
        }
        const Click click = window.plain.clicks[item];
        const auto ticket = window.ticket;
        click(player, ticket);
    }

    bool isOpen(IPlayer& player) const { return open_.count(player.getID()) > 0; }

    /// Which showing is on screen: it changes whenever a window replaces another, and is 0 with none.
    std::uint64_t serialOf(IPlayer& player) const {
        const auto it = open_.find(player.getID());
        return it == open_.end() ? 0 : it->second.serial;
    }

    void close(IPlayer& player) {
        if (!erase(player)) return;
        closedAt_[player.getID()] = Time::now();
        if (!plain_.count(player.getID())) {
            if (auto* draws = queryExtension<IPlayerTextDrawData>(player)) draws->endSelection();
        }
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
        if (!plain_.count(player.getID())) erase(player);
        return true;
    }

private:
    static constexpr int kPlainDialog = 9500;

    struct Window {
        rp::core::SessionTicket ticket{};
        std::uint64_t serial = 0;
        std::vector<int> ids;  // empty for a plain window
        std::unordered_map<int, Click> clicks;
        Plain plain;
    };

    static void showPlain(IPlayer& player, const Plain& plain) {
        auto* dialog = queryExtension<IPlayerDialogData>(player);
        if (!dialog) return;
        std::string body;
        for (const auto& label : plain.labels) body += label + "\n";
        if (body.empty()) body = "(vacío)\n";
        const auto title = rp::domain::utf8ToClient(std::string(rp::domain::theme::kTagGold) + plain.title);
        const auto rows = rp::domain::utf8ToClient(body);
        dialog->show(player, kPlainDialog, DialogStyle_LIST, StringView(title.data(), title.size()),
                     StringView(rows.data(), rows.size()), "Elegir", "Cerrar");
    }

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
    IDialogsComponent*& dialogs_;
    std::unordered_set<int> plain_;  // who asked for plain dialogs
    std::unordered_map<int, Window> open_;
    std::unordered_map<int, TimePoint> closedAt_;
    std::uint64_t shown_ = 0;
};

}  // namespace rp::features
