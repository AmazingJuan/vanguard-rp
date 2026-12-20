#pragma once

#include <sdk.hpp>

#include <Server/Components/Dialogs/dialogs.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "core/session_registry.hpp"
#include "domain/layout.hpp"
#include "domain/text_encoding.hpp"
#include "domain/theme.hpp"
#include "features/feature.hpp"

namespace rp::core {
class PlayerSession;
}

namespace rp::features {

class Panels;
class PlayerTasks;

struct DialogReply {
    int item;          // chosen row of a list
    std::string text;  // typed text, UTF-8
};

/// Questions for people already in the world. Lists are our own clickable menu;
/// typing and confirming use the game's dialogs, of which only the last one counts.
class Dialogs final : public Feature, public PlayerDialogEventHandler {
public:
    using Handler = std::function<void(IPlayer&, rp::core::SessionTicket, const DialogReply&)>;

    Dialogs(PlayerTasks& tasks, IDialogsComponent*& component, Panels& panels);
    void attach() override;
    void detach() override;
    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override;

    /// Whether a question or one of our windows is up for this player.
    /// Asks the server which dialog is up: ours may have been replaced by another one unanswered.
    bool isOpen(IPlayer& player) const;
    /// Choosing closes it, unless it has a name to `stay` under: then it remains, and calling this again with the
    /// same name changes its rows where they are.
    void list(IPlayer& player, const std::string& title, const std::vector<std::string>& rows,
              Handler onChoose, const std::string& stay = {});
    /// Whether the list that stays under that name is still up; and taking it down.
    bool staying(IPlayer& player, const std::string& name) const;
    void finish(IPlayer& player, const std::string& name);
    void input(IPlayer& player, const std::string& title, const std::string& body, Handler onAccept);

    /// A yes or no question; `onYes` runs only on yes.
    void confirm(IPlayer& player, const std::string& title, const std::string& body, Handler onYes);
    void message(IPlayer& player, const std::string& title, const std::string& body);

private:
    static constexpr int kFirstId = 10000;
    static constexpr int kIds = 20000;

    static constexpr std::size_t kRows = 9;

    struct Menu {
        std::string title;
        std::vector<std::string> rows;
        Handler onChoose;
        std::string stay;
    };

    struct Staying {
        std::string name;
        std::size_t page;
        std::uint64_t serial;  // of the window
    };

    /// A column in the middle of the screen.
    void menu(IPlayer& player, const std::shared_ptr<Menu>& menu, std::size_t wanted);

    struct Open {
        int id;
        rp::core::SessionTicket ticket;
        Handler handler;
    };

    void show(IPlayer& player, DialogStyle style, const std::string& title, const std::string& body,
              const std::string& accept, const std::string& cancel, Handler handler);
    void onDialogResponse(IPlayer& player, int dialogId, DialogResponse response, int listItem,
                          StringView inputText) override;

    PlayerTasks& tasks_;
    IDialogsComponent*& component_;  // cleared by the component if it goes away
    Panels& panels_;
    std::unordered_map<int, Open> open_;
    std::unordered_map<int, Staying> staying_;
    int next_ = 0;
};

}  // namespace rp::features
