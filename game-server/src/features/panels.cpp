#include "features/panels.hpp"

#include "core/player_session.hpp"
#include "features/draw.hpp"
#include "features/player_tasks.hpp"

namespace rp::features {

Panels::Canvas::Canvas(IPlayerTextDrawData* draws, std::vector<int>& ids, std::unordered_map<int, Click>& clicks, Plain& plain)
    : draws_(draws), ids_(ids), clicks_(clicks), plain_(plain) {}

void Panels::Canvas::box(Rect at, std::uint32_t colour, Click click) {
    if (!draws_) return;
    // Asked before `click` is moved: arguments are evaluated in any order.
    const bool clickable = static_cast<bool>(click);
    const int id = draw::box(*draws_, at, colour, clickable);
    keep(id, std::move(click));
}

void Panels::Canvas::text(Vector2 at, const std::string& utf8, float size, std::uint32_t colour,
                          TextDrawAlignmentTypes alignment) {
    if (draws_) keep(draw::text(*draws_, at, utf8, size, colour, alignment), {});
}

void Panels::Canvas::heading(Vector2 at, const std::string& utf8, float size, std::uint32_t colour) {
    if (!draws_) plain_.title += " - " + utf8;
    text(at, utf8, size, colour);
}

void Panels::Canvas::model(Rect at, int modelId, std::uint32_t background, const std::string& label, Click click,
                           float zoom, int colour) {
    if (!draws_) return row(label, std::move(click));
    const bool clickable = static_cast<bool>(click);
    const int id = draw::model(*draws_, at, modelId, background, clickable, zoom, colour);
    keep(id, std::move(click));
}

void Panels::Canvas::window(Rect at, const std::string& title, Click close) {
    namespace theme = rp::domain::theme;
    plain_.title = title;
    box(at, theme::kPanel);
    box({at.x, at.y, at.w, 20.0f}, theme::kGold);
    text({at.x + 8.0f, at.y + 4.0f}, title, 1.2f, theme::kPanel);
    box({at.x + at.w - 20.0f, at.y + 3.0f, 16.0f, 14.0f}, theme::kPanel, std::move(close));
    text({at.x + at.w - 12.0f, at.y + 4.5f}, "X", 1.0f, theme::kText, TextDrawAlignment_Center);
}

void Panels::Canvas::button(Rect at, const std::string& label, std::uint32_t background, std::uint32_t colour, Click click) {
    if (!draws_) return row(label, std::move(click));
    box(at, background, std::move(click));
    text({at.x + at.w / 2.0f, at.y + (at.h - 10.0f) / 2.0f}, label, 1.05f, colour, TextDrawAlignment_Center);
}

void Panels::Canvas::line(Rect at, const std::string& label, Click click) {
    namespace theme = rp::domain::theme;
    if (!draws_) return row(label, std::move(click));
    box(at, theme::kCard, std::move(click));
    box({at.x, at.y, 2.0f, at.h}, theme::kGold);
    text({at.x + 7.0f, at.y + 3.5f}, label, 1.0f, theme::kText);
}

void Panels::Canvas::row(const std::string& label, Click click) {
    plain_.labels.push_back(label);
    plain_.clicks.push_back(std::move(click));
}

void Panels::Canvas::keep(int id, Click click) {
    if (id < 0) return;
    ids_.push_back(id);
    if (click) clicks_[id] = std::move(click);
}

Panels::Panels(PlayerTasks& tasks, ITextDrawsComponent*& component, IDialogsComponent*& dialogs)
    : tasks_(tasks), component_(component), dialogs_(dialogs) {}

void Panels::attach() {
    if (component_) component_->getEventDispatcher().addEventHandler(this);
    tasks_.core.getPlayers().getPlayerDamageDispatcher().addEventHandler(this);
    tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
    if (dialogs_) dialogs_->getEventDispatcher().addEventHandler(this);
}

void Panels::detach() {
    if (component_) component_->getEventDispatcher().removeEventHandler(this);
    tasks_.core.getPlayers().getPlayerDamageDispatcher().removeEventHandler(this);
    tasks_.core.getPlayers().getPlayerTextDispatcher().removeEventHandler(this);
    if (dialogs_) dialogs_->getEventDispatcher().removeEventHandler(this);
}

void Panels::onLeave(IPlayer& player, const rp::core::PlayerSession&) {
    open_.erase(player.getID());
    closedAt_.erase(player.getID());
    plain_.erase(player.getID());
}

void Panels::show(IPlayer& player, const std::function<void(Canvas&)>& paint) {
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

bool Panels::onPlayerCommandText(IPlayer& player, StringView message) {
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

void Panels::onDialogResponse(IPlayer& player, int dialogId, DialogResponse response, int listItem, StringView) {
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

std::uint64_t Panels::serialOf(IPlayer& player) const {
    const auto it = open_.find(player.getID());
    return it == open_.end() ? 0 : it->second.serial;
}

void Panels::close(IPlayer& player) {
    if (!erase(player)) return;
    closedAt_[player.getID()] = Time::now();
    if (!plain_.count(player.getID())) {
        if (auto* draws = queryExtension<IPlayerTextDrawData>(player)) draws->endSelection();
    }
}

void Panels::onPlayerClickPlayerTextDraw(IPlayer& player, IPlayerTextDraw& clicked) {
    const auto it = open_.find(player.getID());
    if (it == open_.end() || !tasks_.sessions.find(it->second.ticket)) return;
    const auto button = it->second.clicks.find(clicked.getID());
    if (button == it->second.clicks.end()) return;
    // Copies: what the button does may replace this window.
    const Click click = button->second;
    const auto ticket = it->second.ticket;
    click(player, ticket);
}

bool Panels::onPlayerCancelTextDrawSelection(IPlayer& player) {
    const auto it = closedAt_.find(player.getID());
    if (it != closedAt_.end() && Time::now() - it->second < std::chrono::milliseconds(700)) return true;
    if (!plain_.count(player.getID())) erase(player);
    return true;
}

void Panels::showPlain(IPlayer& player, const Plain& plain) {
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

bool Panels::erase(IPlayer& player) {
    const auto it = open_.find(player.getID());
    if (it == open_.end()) return false;
    if (auto* draws = queryExtension<IPlayerTextDrawData>(player)) {
        for (int id : it->second.ids) draws->release(id);
    }
    open_.erase(it);
    return true;
}

}  // namespace rp::features
