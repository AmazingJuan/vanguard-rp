#include "features/dialogs.hpp"

#include "core/player_session.hpp"
#include "features/panels.hpp"
#include "features/player_tasks.hpp"

namespace rp::features {

Dialogs::Dialogs(PlayerTasks& tasks, IDialogsComponent*& component, Panels& panels)
    : tasks_(tasks), component_(component), panels_(panels) {}

void Dialogs::attach() {
    if (component_) component_->getEventDispatcher().addEventHandler(this);
}

void Dialogs::detach() {
    if (component_) component_->getEventDispatcher().removeEventHandler(this);
}

void Dialogs::onLeave(IPlayer& player, const rp::core::PlayerSession&) {
    open_.erase(player.getID());
    staying_.erase(player.getID());
}

bool Dialogs::isOpen(IPlayer& player) const {
    if (panels_.isOpen(player)) return true;
    auto* dialog = queryExtension<IPlayerDialogData>(player);
    return dialog && dialog->getActiveID() != INVALID_DIALOG_ID;
}

void Dialogs::list(IPlayer& player, const std::string& title, const std::vector<std::string>& rows,
                   Handler onChoose, const std::string& stay) {
    const std::size_t page = staying(player, stay) ? staying_[player.getID()].page : 0;
    menu(player, std::make_shared<Menu>(Menu{title, rows, std::move(onChoose), stay}), page);
}

bool Dialogs::staying(IPlayer& player, const std::string& name) const {
    const auto it = staying_.find(player.getID());
    return !name.empty() && it != staying_.end() && it->second.name == name && panels_.serialOf(player) == it->second.serial;
}

void Dialogs::finish(IPlayer& player, const std::string& name) {
    if (staying(player, name)) panels_.close(player);
}

void Dialogs::input(IPlayer& player, const std::string& title, const std::string& body, Handler onAccept) {
    show(player, DialogStyle_INPUT, title, body, "Aceptar", "Cancelar", std::move(onAccept));
}

void Dialogs::confirm(IPlayer& player, const std::string& title, const std::string& body, Handler onYes) {
    show(player, DialogStyle_MSGBOX, title, body, "Sí", "No", std::move(onYes));
}

void Dialogs::message(IPlayer& player, const std::string& title, const std::string& body) {
    show(player, DialogStyle_MSGBOX, title, body, "Cerrar", "", {});
}

void Dialogs::menu(IPlayer& player, const std::shared_ptr<Menu>& menu, std::size_t wanted) {
    namespace theme = rp::domain::theme;
    const auto page = rp::domain::pageOf(menu->rows.size(), kRows, wanted);
    panels_.show(player, [&](Panels::Canvas& canvas) {
        constexpr float x = 220.0f, y = 130.0f, w = 200.0f, row = 19.0f;
        const auto shown = static_cast<float>(page.to - page.from);
        const float h = 24.0f + shown * row + (page.count > 1 ? row : 0.0f) + 4.0f;
        canvas.window({x, y, w, h}, theme::fit(menu->title, 24),
                      [this](IPlayer& p, rp::core::SessionTicket) { panels_.close(p); });
        float at = y + 24.0f;
        for (std::size_t i = page.from; i < page.to; ++i, at += row) {
            canvas.line({x + 4.0f, at, w - 8.0f, row - 2.0f}, theme::fit(menu->rows[i], 36),
                        [this, menu, i](IPlayer& p, rp::core::SessionTicket t) {
                            const auto window = panels_.serialOf(p);
                            menu->onChoose(p, t, {static_cast<int>(i), {}});
                            // Afterwards: one that opens another window takes this one's place without a gap.
                            if (menu->stay.empty() && panels_.serialOf(p) == window) panels_.close(p);
                        });
        }
        if (page.count > 1) {
            const std::size_t next = (page.number + 1) % page.count;
            canvas.button({x + 4.0f, at, w - 8.0f, row - 2.0f},
                          "Más (" + std::to_string(page.number + 1) + "/" + std::to_string(page.count) + ")",
                          theme::kPanel, theme::kGold,
                          [this, menu, next](IPlayer& p, rp::core::SessionTicket) { this->menu(p, menu, next); });
        }
    });
    if (menu->stay.empty()) staying_.erase(player.getID());
    else staying_[player.getID()] = {menu->stay, page.number, panels_.serialOf(player)};
}

void Dialogs::show(IPlayer& player, DialogStyle style, const std::string& title, const std::string& body,
                   const std::string& accept, const std::string& cancel, Handler handler) {
    auto* dialog = queryExtension<IPlayerDialogData>(player);
    const auto ticket = tasks_.inWorld(player.getID());
    if (!dialog || !ticket) return;
    panels_.close(player);
    const int id = kFirstId + (next_++ % kIds);
    open_.insert_or_assign(player.getID(), Open{id, *ticket, std::move(handler)});
    const auto t = rp::domain::utf8ToClient(std::string(rp::domain::theme::kTagGold) + title);
    const auto b = rp::domain::utf8ToClient(body);
    const auto a = rp::domain::utf8ToClient(accept);
    const auto c = rp::domain::utf8ToClient(cancel);
    dialog->show(player, id, style, StringView(t.data(), t.size()), StringView(b.data(), b.size()),
                 StringView(a.data(), a.size()), StringView(c.data(), c.size()));
}

void Dialogs::onDialogResponse(IPlayer& player, int dialogId, DialogResponse response, int listItem,
                               StringView inputText) {
    const auto it = open_.find(player.getID());
    if (it == open_.end() || it->second.id != dialogId) return;  // stale or forged
    Open answered = std::move(it->second);
    open_.erase(it);
    if (response != DialogResponse_Left || !answered.handler) return;
    if (!tasks_.sessions.find(answered.ticket)) return;
    answered.handler(player, answered.ticket,
                     {listItem, rp::domain::clientToUtf8({inputText.data(), inputText.size()})});
}

}  // namespace rp::features
