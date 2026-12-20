#pragma once

#include <sdk.hpp>

#include <Server/Components/TextDraws/textdraws.hpp>
#include <Server/Components/Dialogs/dialogs.hpp>

#include <chrono>
#include <functional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "core/session_registry.hpp"
#include "domain/layout.hpp"
#include "domain/paint.hpp"
#include "domain/text_encoding.hpp"
#include "domain/theme.hpp"
#include "features/feature.hpp"

namespace rp::core {
class PlayerSession;
}

namespace rp::features {

class PlayerTasks;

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
        Canvas(bool graphic, std::vector<rp::domain::Piece>& pieces, std::vector<Click>& clicks, Plain& plain);

        void box(Rect at, std::uint32_t colour, Click click = {});
        void text(Vector2 at, const std::string& utf8, float size, std::uint32_t colour,
                  TextDrawAlignmentTypes alignment = TextDrawAlignment_Left);

        /// The name of what is chosen.
        void heading(Vector2 at, const std::string& utf8, float size, std::uint32_t colour);
        void model(Rect at, int modelId, std::uint32_t background, const std::string& label, Click click,
                   float zoom = 1.0f, int colour = 1);

        /// The frame every window shares: dark body, gold title bar and a close button.
        void window(Rect at, const std::string& title, Click close);
        void button(Rect at, const std::string& label, std::uint32_t background, std::uint32_t colour, Click click);

        /// A full-width button with its text on the left.
        void line(Rect at, const std::string& label, Click click);

        /// Whether the window is painted (and not a list of rows).
        bool graphic() const { return graphic_; }

        /// A row of the plain version only.
        void row(const std::string& label, Click click);
    private:
        void keep(rp::domain::Piece piece, Click click);

        bool graphic_;
        std::vector<rp::domain::Piece>& pieces_;
        std::vector<Click>& clicks_;  // one per piece, empty for what is not a button
        Plain& plain_;
    };

    Panels(PlayerTasks& tasks, ITextDrawsComponent*& component, IDialogsComponent*& dialogs);
    void attach() override;
    void detach() override;

    /// Nobody shops from the floor.
    void onPlayerDeath(IPlayer& player, IPlayer*, int) override { close(player); }

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override;

    /// Replaces whatever was open. The same window with other data only changes what is different.
    void show(IPlayer& player, const std::function<void(Canvas&)>& paint);
    bool onPlayerCommandText(IPlayer& player, StringView message) override;
    void onDialogResponse(IPlayer& player, int dialogId, DialogResponse response, int listItem, StringView) override;

    bool isOpen(IPlayer& player) const { return open_.count(player.getID()) > 0; }

    /// Which showing is on screen: it changes whenever a window replaces another, and is 0 with none.
    std::uint64_t serialOf(IPlayer& player) const;
    void close(IPlayer& player);
    void onPlayerClickPlayerTextDraw(IPlayer& player, IPlayerTextDraw& clicked) override;

    /// Escape. The client also reports it right after we hide the mouse ourselves.
    bool onPlayerCancelTextDrawSelection(IPlayer& player) override;

private:
    static constexpr int kPlainDialog = 9500;

    struct Window {
        rp::core::SessionTicket ticket{};
        std::uint64_t serial = 0;
        std::vector<int> ids;  // empty for a plain window; one per piece otherwise, -1 for what could not be made
        std::vector<rp::domain::Piece> pieces;
        std::vector<Click> clicks;
        Plain plain;
    };

    static int create(IPlayerTextDrawData& draws, const rp::domain::Piece& piece);
    /// Turns what is on screen into the new painting without taking it down. False when it cannot be done.
    static bool update(IPlayerTextDrawData& draws, const Window& shown, const std::vector<rp::domain::Piece>& wanted);
    static void showPlain(IPlayer& player, const Plain& plain);
    bool erase(IPlayer& player);

    PlayerTasks& tasks_;
    ITextDrawsComponent*& component_;
    IDialogsComponent*& dialogs_;
    std::unordered_set<int> plain_;  // who asked for plain dialogs
    std::unordered_map<int, Window> open_;
    std::unordered_map<int, TimePoint> closedAt_;
    std::uint64_t shown_ = 0;
};

}  // namespace rp::features
