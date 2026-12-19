#pragma once

#include <sdk.hpp>

#include <algorithm>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "domain/layout.hpp"
#include "domain/theme.hpp"
#include "features/feature.hpp"
#include "features/panels.hpp"
#include "features/player_tasks.hpp"

namespace rp::features {

/// The N window: one frame (title, tabs, close) shared by every section. Each feature registers
/// its section, loads what it needs and paints only the content. Changing tab replaces the window
/// in place; an answer that arrives after the person moved on, or closed it, is dropped.
class PersonalWindow final : public Feature {
public:
    using Ticket = rp::core::SessionTicket;
    using Paint = std::function<void(Panels::Canvas&)>;

    struct Section {
        std::string id;
        std::string label;  // the tab
        int order = 0;      // left to right
        /// Whether this person gets the tab; empty means always.
        std::function<bool(IPlayer&, Ticket)> available;
        /// Loads what is needed and calls `show` with the content.
        std::function<void(IPlayer&, Ticket)> open;
    };

    PersonalWindow(PlayerTasks& tasks, Panels& panels) : tasks_(tasks), panels_(panels) {}

    void add(Section section) {
        sections_.push_back(std::move(section));
        std::stable_sort(sections_.begin(), sections_.end(),
                         [](const Section& a, const Section& b) { return a.order < b.order; });
    }

    /// Opens the window on a section (or changes to it).
    void go(IPlayer& player, Ticket ticket, const std::string& id) {
        const auto* section = find(id);
        if (!section) return;
        wanted_[player.getID()] = {id, 0};
        section->open(player, ticket);
    }

    /// Marks `id` as what the person is looking at, to paint it later with `show` without going through `open`.
    void want(IPlayer& player, const std::string& id) { wanted_[player.getID()] = {id, 0}; }

    /// Where the N key lands: a feature may send it to its own section. The bag by default.
    void landing(std::function<std::string(IPlayer&, Ticket)> pick) { landing_ = std::move(pick); }

    std::string landingFor(IPlayer& player, Ticket ticket) const {
        const std::string id = landing_ ? landing_(player, ticket) : std::string();
        return id.empty() ? "bag" : id;
    }

    /// Paints `content` inside the frame, if `id` is still what the person asked for.
    bool show(IPlayer& player, const std::string& id, const Paint& content) {
        const auto it = wanted_.find(player.getID());
        if (it == wanted_.end() || it->second.id != id) return false;
        if (it->second.serial && panels_.serialOf(player) != it->second.serial) return false;
        const auto ticket = tasks_.inWorld(player.getID());
        if (!ticket) return false;
        panels_.show(player, [&](Panels::Canvas& canvas) {
            canvas.window(rp::domain::screen::kPersonal, "Tu menú",
                          [this](IPlayer& p, Ticket) { close(p); });
            content(canvas);
            tabs(canvas, player, *ticket, id);
        });
        it->second.serial = panels_.serialOf(player);
        return true;
    }

    /// Whether the window is on screen at section `id` (to refresh it when something changed).
    bool shows(IPlayer& player, const std::string& id) const {
        const auto it = wanted_.find(player.getID());
        return it != wanted_.end() && it->second.id == id && it->second.serial &&
               panels_.serialOf(player) == it->second.serial;
    }

    void close(IPlayer& player) {
        wanted_.erase(player.getID());
        panels_.close(player);
    }

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override { wanted_.erase(player.getID()); }

private:
    struct Wanted {
        std::string id;
        std::uint64_t serial;  // of the showing, 0 until it is painted
    };

    const Section* find(const std::string& id) const {
        for (const auto& s : sections_) {
            if (s.id == id) return &s;
        }
        return nullptr;
    }

    /// The row of tabs, the current one in gold. In a plain window the others are rows, at the end.
    void tabs(Panels::Canvas& canvas, IPlayer& player, Ticket ticket, const std::string& current) {
        namespace theme = rp::domain::theme;
        std::size_t slot = 0;
        for (const auto& section : sections_) {
            if (section.available && !section.available(player, ticket)) continue;
            const bool here = section.id == current;
            if (!canvas.graphic() && here) continue;
            if (slot >= rp::domain::screen::kTabsMax) break;
            canvas.button(rp::domain::screen::personalTab(slot++), section.label, here ? theme::kGold : theme::kCard,
                          here ? theme::kPanel : theme::kText,
                          [this, id = section.id](IPlayer& p, Ticket t) { go(p, t, id); });
        }
    }

    PlayerTasks& tasks_;
    Panels& panels_;
    std::function<std::string(IPlayer&, Ticket)> landing_;
    std::vector<Section> sections_;
    std::unordered_map<int, Wanted> wanted_;
};

}  // namespace rp::features
