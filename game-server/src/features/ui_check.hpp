#pragma once

#include <sdk.hpp>

#include <string>
#include <unordered_map>
#include <vector>

#include "features/draw.hpp"
#include "features/feature.hpp"
#include "features/player_tasks.hpp"

namespace rp::features {

/// "/uiprueba": shows where the screen thinks its centre and edges are, and which
/// kinds of button answer to the mouse on this client. Again to remove it.
class UiCheck final : public Feature, public PlayerTextEventHandler, public TextDrawEventHandler {
public:
    UiCheck(PlayerTasks& tasks, ITextDrawsComponent*& component) : tasks_(tasks), component_(component) {}

    void attach() override {
        tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
        if (component_) component_->getEventDispatcher().addEventHandler(this);
    }

    void detach() override {
        tasks_.core.getPlayers().getPlayerTextDispatcher().removeEventHandler(this);
        if (component_) component_->getEventDispatcher().removeEventHandler(this);
    }

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override { shown_.erase(player.getID()); }

    bool onPlayerCommandText(IPlayer& player, StringView message) override {
        if (std::string_view(message.data(), message.size()) != "/uiprueba") return false;
        auto* draws = queryExtension<IPlayerTextDrawData>(player);
        if (!draws || !tasks_.inWorld(player.getID())) return true;
        if (shown_.count(player.getID())) {
            remove(player, *draws);
            return true;
        }
        Screen& screen = shown_[player.getID()];
        constexpr std::uint32_t red = 0xFF3030FF, gold = 0xF2B134FF, dark = 0x1C2434FF, white = 0xFFFFFFFF;
        const auto keep = [&](int id) { screen.ids.push_back(id); };
        // A cross at the centre and a frame 20 units inside the edges.
        keep(draw::box(*draws, {319.0f, 0.0f, 2.0f, 448.0f}, red));
        keep(draw::box(*draws, {0.0f, 223.0f, 640.0f, 2.0f}, red));
        keep(draw::box(*draws, {20.0f, 20.0f, 600.0f, 2.0f}, gold));
        keep(draw::box(*draws, {20.0f, 426.0f, 600.0f, 2.0f}, gold));
        keep(draw::box(*draws, {20.0f, 20.0f, 2.0f, 408.0f}, gold));
        keep(draw::box(*draws, {618.0f, 20.0f, 2.0f, 408.0f}, gold));
        keep(draw::text(*draws, {320.0f, 40.0f}, "ESTE TEXTO VA CENTRADO", 1.4f, white, TextDrawAlignment_Center));

        const auto button = [&](int id, const char* name) {
            screen.ids.push_back(id);
            screen.buttons[id] = name;
        };
        button(draw::box(*draws, {80.0f, 100.0f, 100.0f, 60.0f}, dark, true), "A (caja)");
        keep(draw::text(*draws, {130.0f, 124.0f}, "A", 2.0f, white, TextDrawAlignment_Center));
        button(draw::model(*draws, {200.0f, 100.0f, 100.0f, 60.0f}, 1240, dark, true), "B (modelo 3D)");
        keep(draw::text(*draws, {250.0f, 162.0f}, "B", 1.4f, white, TextDrawAlignment_Center));

        // A text with its own click area, the other way of making buttons.
        if (IPlayerTextDraw* c = draws->create({340.0f, 124.0f}, "BOTON_C")) {
            c->setStyle(TextDrawStyle_1).setLetterSize({0.4f, 1.8f}).setTextSize({440.0f, 18.0f}).setSelectable(true);
            button(draw::finish(c), "C (texto)");
        }
        draws->beginSelection(draw::rgba(gold));
        PlayerTasks::say(player, "Haz clic en A, B y C. Saca una captura con F8. Esc y /uiprueba para quitarlo.");
        return true;
    }

    void onPlayerClickPlayerTextDraw(IPlayer& player, IPlayerTextDraw& clicked) override {
        const auto it = shown_.find(player.getID());
        if (it == shown_.end()) return;
        const auto button = it->second.buttons.find(clicked.getID());
        if (button == it->second.buttons.end()) return;
        const std::string name = button->second;
        tasks_.core.printLn("[ui] click %s from %d", name.c_str(), player.getID());
        PlayerTasks::say(player, "Clic recibido: " + name);
    }

    bool onPlayerCancelTextDrawSelection(IPlayer& player) override {
        if (shown_.count(player.getID())) tasks_.core.printLn("[ui] selection cancelled by %d", player.getID());
        return false;  // the other windows listen too
    }

private:
    struct Screen {
        std::vector<int> ids;
        std::unordered_map<int, std::string> buttons;
    };

    void remove(IPlayer& player, IPlayerTextDrawData& draws) {
        for (int id : shown_[player.getID()].ids) {
            if (id >= 0) draws.release(id);
        }
        shown_.erase(player.getID());
        draws.endSelection();
    }

    PlayerTasks& tasks_;
    ITextDrawsComponent*& component_;
    std::unordered_map<int, Screen> shown_;
};

}  // namespace rp::features
