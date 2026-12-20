#include "features/panels.hpp"

#include <algorithm>

#include "core/player_session.hpp"
#include "features/draw.hpp"
#include "features/player_tasks.hpp"

namespace rp::features {

Panels::Canvas::Canvas(bool graphic, std::vector<rp::domain::Piece>& pieces, std::vector<Click>& clicks, Plain& plain)
    : graphic_(graphic), pieces_(pieces), clicks_(clicks), plain_(plain) {}

void Panels::Canvas::box(Rect at, std::uint32_t colour, Click click) {
    rp::domain::Piece piece;
    piece.at = at;
    piece.colour = colour;
    keep(std::move(piece), std::move(click));
}

void Panels::Canvas::text(Vector2 at, const std::string& utf8, float size, std::uint32_t colour,
                          TextDrawAlignmentTypes alignment) {
    rp::domain::Piece piece;
    piece.kind = rp::domain::Piece::Kind::Text;
    piece.at = {at.x, at.y, 0.0f, 0.0f};
    piece.colour = colour;
    piece.text = utf8;
    piece.size = size;
    piece.alignment = static_cast<int>(alignment);
    keep(std::move(piece), {});
}

void Panels::Canvas::heading(Vector2 at, const std::string& utf8, float size, std::uint32_t colour) {
    if (!graphic_) plain_.title += " - " + utf8;
    text(at, utf8, size, colour);
}

void Panels::Canvas::model(Rect at, int modelId, std::uint32_t background, const std::string& label, Click click,
                           float zoom, int colour) {
    if (!graphic_) return row(label, std::move(click));
    rp::domain::Piece piece;
    piece.kind = rp::domain::Piece::Kind::Model;
    piece.at = at;
    piece.colour = background;
    piece.model = modelId;
    piece.zoom = zoom;
    piece.modelColour = colour;
    keep(std::move(piece), std::move(click));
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
    if (!graphic_) return row(label, std::move(click));
    box(at, background, std::move(click));
    text({at.x + at.w / 2.0f, at.y + (at.h - 10.0f) / 2.0f}, label, 1.05f, colour, TextDrawAlignment_Center);
}

void Panels::Canvas::line(Rect at, const std::string& label, Click click) {
    namespace theme = rp::domain::theme;
    if (!graphic_) return row(label, std::move(click));
    box(at, theme::kCard, std::move(click));
    box({at.x, at.y, 2.0f, at.h}, theme::kGold);
    text({at.x + 7.0f, at.y + 3.5f}, label, 1.0f, theme::kText);
}

void Panels::Canvas::row(const std::string& label, Click click) {
    plain_.labels.push_back(label);
    plain_.clicks.push_back(std::move(click));
}

void Panels::Canvas::keep(rp::domain::Piece piece, Click click) {
    if (!graphic_) return;
    piece.clickable = static_cast<bool>(click);
    pieces_.push_back(std::move(piece));
    clicks_.push_back(std::move(click));
}

int Panels::create(IPlayerTextDrawData& draws, const rp::domain::Piece& p) {
    using Kind = rp::domain::Piece::Kind;
    switch (p.kind) {
        case Kind::Text:
            return draw::text(draws, {p.at.x, p.at.y}, p.text, p.size, p.colour,
                              static_cast<TextDrawAlignmentTypes>(p.alignment));
        case Kind::Model: return draw::model(draws, p.at, p.model, p.colour, p.clickable, p.zoom, p.modelColour);
        default: return draw::box(draws, p.at, p.colour, p.clickable);
    }
}

bool Panels::update(IPlayerTextDrawData& draws, const Window& shown, const std::vector<rp::domain::Piece>& wanted) {
    if (shown.ids.size() != wanted.size() || !rp::domain::sameLayout(shown.pieces, wanted)) return false;
    for (const int id : shown.ids) {
        if (id < 0 || !draws.get(id)) return false;
    }
    for (std::size_t i = 0; i < wanted.size(); ++i) {
        const auto &before = shown.pieces[i], &now = wanted[i];
        IPlayerTextDraw* d = draws.get(shown.ids[i]);
        if (before.text != now.text) {
            const std::string text = draw::screenText(now.text);
            d->setText(StringView(text.data(), text.size()));
        }
        if (!rp::domain::looksChanged(before, now)) continue;
        d->setPosition({now.at.x, now.at.y});
        if (now.kind == rp::domain::Piece::Kind::Model) {
            d->setPreviewModel(now.model)
                .setPreviewVehicleColour(now.modelColour, now.modelColour)
                .setPreviewZoom(now.zoom)
                .setBackgroundColour(draw::rgba(now.colour));
        } else {
            d->setColour(draw::rgba(now.colour));
        }
        d->show();  // only this one is sent again
    }
    return true;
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
    Window window;
    window.ticket = *ticket;
    window.serial = ++shown_;
    Canvas canvas(graphic, window.pieces, window.clicks, window.plain);
    paint(canvas);
    const auto before = open_.find(player.getID());
    if (draws && before != open_.end() && update(*draws, before->second, window.pieces)) {
        window.ids = std::move(before->second.ids);
    } else {
        // The new one goes up before the old one comes down: in between there would be nothing on screen.
        const auto paintAll = [&] {
            for (const auto& piece : window.pieces) window.ids.push_back(create(*draws, piece));
            return std::find(window.ids.begin(), window.ids.end(), -1) == window.ids.end();
        };
        if (draws && !paintAll() && before != open_.end()) {  // no room for both
            for (const int id : window.ids) if (id >= 0) draws->release(id);
            window.ids.clear();
            erase(player);
            paintAll();
        }
        erase(player);
    }
    const Plain plain = window.plain;
    open_.insert_or_assign(player.getID(), std::move(window));
    if (draws && !draws->isSelecting()) draws->beginSelection(draw::rgba(rp::domain::theme::kGold));
    else if (!draws) showPlain(player, plain);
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
    const auto serial = window.serial;
    click(player, ticket);
    // The game takes its dialog away on any answer: a window that is still open is shown again.
    const auto after = open_.find(player.getID());
    if (after != open_.end() && after->second.serial == serial) showPlain(player, after->second.plain);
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
    } else if (auto* dialog = queryExtension<IPlayerDialogData>(player); dialog && dialog->getActiveID() == kPlainDialog) {
        dialog->hide(player);
    }
}

void Panels::onPlayerClickPlayerTextDraw(IPlayer& player, IPlayerTextDraw& clicked) {
    const auto it = open_.find(player.getID());
    if (it == open_.end() || !tasks_.sessions.find(it->second.ticket)) return;
    const auto& ids = it->second.ids;
    const auto piece = static_cast<std::size_t>(std::find(ids.begin(), ids.end(), clicked.getID()) - ids.begin());
    if (piece >= ids.size() || !it->second.clicks[piece]) return;
    // Copies: what the button does may replace this window.
    const Click click = it->second.clicks[piece];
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
        for (int id : it->second.ids) if (id >= 0) draws->release(id);
    }
    open_.erase(it);
    return true;
}

}  // namespace rp::features
