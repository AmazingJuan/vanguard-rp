#include "features/personal_window.hpp"

#include "core/player_session.hpp"
#include "features/player_tasks.hpp"

namespace rp::features {

void PersonalWindow::add(Section section) {
    sections_.push_back(std::move(section));
    std::stable_sort(sections_.begin(), sections_.end(),
                     [](const Section& a, const Section& b) { return a.order < b.order; });
}

void PersonalWindow::go(IPlayer& player, Ticket ticket, const std::string& id) {
    const auto* section = find(id);
    if (!section) return;
    wanted_[player.getID()] = {id, 0};
    section->open(player, ticket);
}

std::string PersonalWindow::landingFor(IPlayer& player, Ticket ticket) const {
    const std::string id = landing_ ? landing_(player, ticket) : std::string();
    return id.empty() ? "bag" : id;
}

bool PersonalWindow::show(IPlayer& player, const std::string& id, const Paint& content) {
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

bool PersonalWindow::shows(IPlayer& player, const std::string& id) const {
    const auto it = wanted_.find(player.getID());
    return it != wanted_.end() && it->second.id == id && it->second.serial &&
           panels_.serialOf(player) == it->second.serial;
}

void PersonalWindow::close(IPlayer& player) {
    wanted_.erase(player.getID());
    panels_.close(player);
}

const PersonalWindow::Section* PersonalWindow::find(const std::string& id) const {
    for (const auto& s : sections_) {
        if (s.id == id) return &s;
    }
    return nullptr;
}

void PersonalWindow::tabs(Panels::Canvas& canvas, IPlayer& player, Ticket ticket, const std::string& current) {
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

}  // namespace rp::features
