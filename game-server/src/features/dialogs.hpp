#pragma once

#include <sdk.hpp>

#include <Server/Components/Dialogs/dialogs.hpp>

#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "domain/text_encoding.hpp"
#include "features/feature.hpp"
#include "features/player_tasks.hpp"

namespace rp::features {

struct DialogReply {
    int item;          // chosen row of a list
    std::string text;  // typed text, UTF-8
};

/// Dialogs for people already in the world. A person has one open at a time, and
/// only the answer to that one is accepted.
class Dialogs final : public Feature, public PlayerDialogEventHandler {
public:
    using Handler = std::function<void(IPlayer&, rp::core::SessionTicket, const DialogReply&)>;

    Dialogs(PlayerTasks& tasks, IDialogsComponent*& component) : tasks_(tasks), component_(component) {}

    void attach() override {
        if (component_) component_->getEventDispatcher().addEventHandler(this);
    }

    void detach() override {
        if (component_) component_->getEventDispatcher().removeEventHandler(this);
    }

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override {
        open_.erase(player.getID());
    }

    void list(IPlayer& player, const std::string& title, const std::vector<std::string>& rows,
              Handler onChoose) {
        std::string body;
        for (const auto& row : rows) body += row + "\n";
        show(player, DialogStyle_LIST, title, body, "Elegir", "Cerrar", std::move(onChoose));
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
        const int id = kFirstId + (next_++ % kIds);
        open_.insert_or_assign(player.getID(), Open{id, *ticket, std::move(handler)});
        const auto t = rp::domain::utf8ToClient(title);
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
    std::unordered_map<int, Open> open_;
    int next_ = 0;
};

}  // namespace rp::features
