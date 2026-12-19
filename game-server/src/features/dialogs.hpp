#pragma once

#include <sdk.hpp>

#include <Server/Components/Dialogs/dialogs.hpp>

#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "domain/layout.hpp"
#include "domain/text_encoding.hpp"
#include "domain/theme.hpp"
#include "features/feature.hpp"
#include "features/panels.hpp"
#include "features/player_tasks.hpp"

namespace rp::features {

struct DialogReply {
    int item;          // chosen row of a list
    std::string text;  // typed text, UTF-8
};

/// Questions for people already in the world. Lists are our own clickable menu;
/// typing and confirming use the game's dialogs, of which only the last one counts.
class Dialogs final : public Feature, public PlayerDialogEventHandler {
public:
    using Handler = std::function<void(IPlayer&, rp::core::SessionTicket, const DialogReply&)>;

    Dialogs(PlayerTasks& tasks, IDialogsComponent*& component, Panels& panels)
        : tasks_(tasks), component_(component), panels_(panels) {}

    void attach() override {
        if (component_) component_->getEventDispatcher().addEventHandler(this);
    }

    void detach() override {
        if (component_) component_->getEventDispatcher().removeEventHandler(this);
    }

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override {
        open_.erase(player.getID());
    }

    /// Whether a question or one of our windows is up for this player.
    /// Asks the server which dialog is up: ours may have been replaced by another one unanswered.
    bool isOpen(IPlayer& player) const {
        if (panels_.isOpen(player)) return true;
        auto* dialog = queryExtension<IPlayerDialogData>(player);
        return dialog && dialog->getActiveID() != INVALID_DIALOG_ID;
    }

    void list(IPlayer& player, const std::string& title, const std::vector<std::string>& rows,
              Handler onChoose) {
        menu(player, std::make_shared<Menu>(Menu{title, rows, std::move(onChoose)}), 0);
    }

    void input(IPlayer& player, const std::string& title, const std::string& body, Handler onAccept) {
        show(player, DialogStyle_INPUT, title, body, "Aceptar", "Cancelar", std::move(onAccept));
    }

    /// A yes or no question; `onYes` runs only on yes.
    void confirm(IPlayer& player, const std::string& title, const std::string& body, Handler onYes) {
        show(player, DialogStyle_MSGBOX, title, body, "Sí", "No", std::move(onYes));
    }

    void message(IPlayer& player, const std::string& title, const std::string& body) {
        show(player, DialogStyle_MSGBOX, title, body, "Cerrar", "", {});
    }

private:
    static constexpr int kFirstId = 10000;
    static constexpr int kIds = 20000;

    static constexpr std::size_t kRows = 9;

    struct Menu {
        std::string title;
        std::vector<std::string> rows;
        Handler onChoose;
    };

    /// A column in the middle of the screen.
    void menu(IPlayer& player, const std::shared_ptr<Menu>& menu, std::size_t wanted) {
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
                                panels_.close(p);
                                menu->onChoose(p, t, {static_cast<int>(i), {}});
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
    }

    struct Open {
        int id;
        rp::core::SessionTicket ticket;
        Handler handler;
    };

    void show(IPlayer& player, DialogStyle style, const std::string& title, const std::string& body,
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

    void onDialogResponse(IPlayer& player, int dialogId, DialogResponse response, int listItem,
                          StringView inputText) override {
        const auto it = open_.find(player.getID());
        if (it == open_.end() || it->second.id != dialogId) return;  // stale or forged
        Open answered = std::move(it->second);
        open_.erase(it);
        if (response != DialogResponse_Left || !answered.handler) return;
        if (!tasks_.sessions.find(answered.ticket)) return;
        answered.handler(player, answered.ticket,
                         {listItem, rp::domain::clientToUtf8({inputText.data(), inputText.size()})});
    }

    PlayerTasks& tasks_;
    IDialogsComponent*& component_;  // cleared by the component if it goes away
    Panels& panels_;
    std::unordered_map<int, Open> open_;
    int next_ = 0;
};

}  // namespace rp::features
