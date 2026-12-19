#include "features/gps.hpp"

#include "core/player_session.hpp"
#include "core/session_registry.hpp"
#include "features/hud.hpp"
#include "features/item_grid.hpp"
#include "features/panels.hpp"
#include "features/personal_window.hpp"
#include "features/player_tasks.hpp"

namespace rp::features {

Gps::Gps(PlayerTasks& tasks, ICheckpointsComponent*& component, PersonalWindow& personal, Hud& hud)
    : tasks_(tasks), component_(component), personal_(personal), hud_(hud) {}

std::vector<Place> Gps::places() const {
    std::vector<Place> all;
    for (const auto& source : sources_) source(all);
    return all;
}

void Gps::attach() {
    if (component_) component_->getEventDispatcher().addEventHandler(this);
    tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
    personal_.add({"gps", "GPS", 10, {}, [this](IPlayer& p, rp::core::SessionTicket) { showPlaces(p, 0); }});
}

void Gps::detach() {
    if (component_) component_->getEventDispatcher().removeEventHandler(this);
    tasks_.core.getPlayers().getPlayerTextDispatcher().removeEventHandler(this);
}

void Gps::onLeave(IPlayer& player, const rp::core::PlayerSession&) {
    marks_.erase(player.getID());
}

void Gps::guideTo(IPlayer& player, const Place& place, Arrival onArrive) {
    auto* data = queryExtension<IPlayerCheckpointData>(player);
    if (!data) return;
    ICheckpointData& checkpoint = data->getCheckpoint();
    checkpoint.disable();
    checkpoint.setPosition(place.position);
    checkpoint.setRadius(kRadius);
    checkpoint.enable();
    marks_.insert_or_assign(player.getID(), Mark{place, std::move(onArrive)});
    refresh(player, place);
}

void Gps::clear(IPlayer& player) {
    if (!marks_.erase(player.getID())) return;
    if (auto* data = queryExtension<IPlayerCheckpointData>(player)) data->getCheckpoint().disable();
    hud_.guide(player, "");
}

void Gps::onTick(TimePoint now) {
    if (now - lastRefresh_ < std::chrono::seconds(1)) return;
    lastRefresh_ = now;
    for (const auto& [id, mark] : marks_) {
        if (IPlayer* player = tasks_.core.getPlayers().get(id)) refresh(*player, mark.place);
    }
}

void Gps::onPlayerEnterCheckpoint(IPlayer& player) {
    const auto it = marks_.find(player.getID());
    if (it == marks_.end()) return;
    const Mark mark = it->second;
    clear(player);
    hud_.notice(player, "Has llegado: " + mark.place.name);
    if (mark.onArrive) mark.onArrive(player);
}

bool Gps::onPlayerCommandText(IPlayer& player, StringView message) {
    if (std::string_view(message.data(), message.size()) != "/gps") return false;
    if (const auto ticket = tasks_.inWorld(player.getID())) personal_.go(player, *ticket, "gps");
    return true;
}

void Gps::showPlaces(IPlayer& player, std::size_t wantedPage) {
    namespace theme = rp::domain::theme;
    const bool outdoors = !player.getInterior() && !player.getVirtualWorld();
    const Vector3 here = player.getPosition();
    std::vector<std::pair<float, Place>> sorted;
    for (auto& place : places()) {
        const float dx = here.x - place.position.x, dy = here.y - place.position.y;
        sorted.emplace_back(outdoors ? std::sqrt(dx * dx + dy * dy) : 0.0f, std::move(place));
    }
    if (outdoors) {
        std::stable_sort(sorted.begin(), sorted.end(),
                         [](const auto& a, const auto& b) { return a.first < b.first; });
    }
    const auto page = rp::domain::pageOf(sorted.size(), kGridSlots, wantedPage);
    std::vector<rp::domain::Item> items;
    std::vector<Place> shown;
    for (std::size_t i = page.from; i < page.to; ++i) {
        const auto& [metres, place] = sorted[i];
        items.push_back({place.name, place.name, outdoors ? static_cast<int>(metres) : -1, false, 0, place.model,
                         place.zoom});
        shown.push_back(place);
    }
    const bool active = marked(player);
    const std::string current = active ? marks_.at(player.getID()).place.name : std::string();
    personal_.show(player, "gps", [&](Panels::Canvas& canvas) {
        itemGrid(
            canvas, {rp::domain::screen::kGrid.x, rp::domain::screen::kGrid.y}, items, -1,
            [](const rp::domain::Item& i) { return i.quantity < 0 ? std::string() : std::to_string(i.quantity) + " m"; },
            [this, shown](int i) -> Click {
                return [this, place = shown[i]](IPlayer& p, rp::core::SessionTicket) {
                    personal_.close(p);
                    guideTo(p, place);
                    PlayerTasks::say(p, "Marcado en el radar: " + place.name + ".");
                };
            });
        const auto side = rp::domain::screen::kSide;
        if (sorted.empty()) {
            canvas.text({side.x, side.y + 4.0f}, "No hay sitios.", 1.0f, theme::kMuted);
        } else {
            canvas.text({side.x, side.y + 4.0f}, "Toca un sitio", 0.9f, theme::kMuted);
            canvas.text({side.x, side.y + 15.0f}, "para marcarlo.", 0.9f, theme::kMuted);
        }
        if (active) {
            canvas.text({side.x, side.y + 40.0f}, "Marca:", 0.9f, theme::kMuted);
            canvas.text({side.x, side.y + 51.0f}, theme::fit(current, 16), 0.9f, theme::kGold);
            canvas.button({side.x, side.y + 66.0f, side.w, 18.0f}, "Quitar marca", theme::kCard, theme::kDanger,
                          [this, page = page.number](IPlayer& p, rp::core::SessionTicket) {
                              clear(p);
                              showPlaces(p, page);
                          });
        }
        if (page.count > 1) {
            canvas.button({side.x, side.y + 110.0f, side.w, 18.0f},
                          "Más " + std::to_string(page.number + 1) + "/" + std::to_string(page.count),
                          theme::kCard, theme::kGold,
                          [this, next = (page.number + 1) % page.count](IPlayer& p, rp::core::SessionTicket) {
                              showPlaces(p, next);
                          });
        }
    });
}

void Gps::refresh(IPlayer& player, const Place& place) {
    const Vector3 d = player.getPosition() - place.position;
    const int metres = static_cast<int>(std::sqrt(d.x * d.x + d.y * d.y));
    hud_.guide(player, player.getInterior() ? std::string()
                                            : place.name + ": " + std::to_string(metres) + " m");
}

}  // namespace rp::features
