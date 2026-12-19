#pragma once

#include <sdk.hpp>

#include <chrono>
#include <string>
#include <unordered_map>
#include <unordered_set>

#include "domain/board_text.hpp"
#include "domain/help.hpp"
#include "domain/layout.hpp"
#include "domain/theme.hpp"
#include "features/doors.hpp"
#include "features/feature.hpp"
#include "features/gps.hpp"
#include "features/personal_window.hpp"
#include "features/player_tasks.hpp"
#include "features/proximity.hpp"

namespace rp::features {

/// /ayuda says what can be done where you are; /duda asks everyone.
class Help final : public Feature, public PlayerTextEventHandler {
public:
    Help(PlayerTasks& tasks, Doors& doors, Gps& gps, PersonalWindow& personal)
        : tasks_(tasks), doors_(doors), gps_(gps), personal_(personal) {}

    void attach() override {
        tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
        personal_.add({"help", "Ayuda", 50, {}, [this](IPlayer& p, rp::core::SessionTicket) { help(p); }});
    }

    void detach() override {
        tasks_.core.getPlayers().getPlayerTextDispatcher().removeEventHandler(this);
    }

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override {
        asked_.erase(player.getID());
        muted_.erase(player.getID());
    }

    bool onPlayerCommandText(IPlayer& player, StringView message) override {
        const std::string_view input{message.data(), message.size()};
        const auto question = rp::domain::parseQuestion(input);
        if (input != "/ayuda" && input != "/dudas" && !question) return false;
        if (!tasks_.inWorld(player.getID())) return true;
        if (question) ask(player, rp::domain::clientToUtf8(*question));
        else if (input == "/dudas") toggle(player);
        else personal_.go(player, *tasks_.inWorld(player.getID()), "help");
        return true;
    }

private:
    static constexpr std::chrono::seconds kBetweenQuestions{15};
    static constexpr float kNearPlace = 40.0f;

    /// The section: what can be done where you are, then the keys and commands.
    void help(IPlayer& player) {
        namespace theme = rp::domain::theme;
        const std::string tip(rp::domain::tipFor(around(player)));
        const std::vector<std::string> lines{
            "F: usar lo que tienes cerca (puertas, tiendas, trabajos, personas).",
            "N: este menú. Cambia de sección con las pestañas de arriba.",
            "Comandos: /tablon, /gps, /inv, /guia, /reglas, /bug, /menus",
            "Chat: /me /do /b (fuera de rol) /g /s",
            "Preguntar a todos: /duda texto. /dudas oculta o muestra las dudas."};
        const Click nothing = [](IPlayer&, rp::core::SessionTicket) {};
        personal_.show(player, "help", [&](Panels::Canvas& canvas) {
            const auto top = rp::domain::screen::kContent;
            float y = top.y + 4.0f;
            const auto say = [&](const std::string& text, std::uint32_t colour, float gap) {
                for (const auto& part : rp::domain::wrap(text, 88)) {
                    if (canvas.graphic()) canvas.text({top.x + 2.0f, y}, part, 0.95f, colour);
                    else canvas.row(part, nothing);
                    y += 11.0f;
                }
                y += gap;
            };
            say(tip, theme::kGold, 6.0f);
            for (const auto& line : lines) say(line, theme::kText, 3.0f);
        });
    }

    rp::domain::Surroundings around(IPlayer& player) {
        rp::domain::Surroundings at;
        at.driving = player.getState() == PlayerState_Driver;
        at.shop = doors_.shopAround(player) != nullptr;
        at.indoors = player.getInterior() != 0;
        if (at.indoors) return at;
        for (const auto& place : gps_.places()) {
            if (!within(player.getPosition(), place.position, kNearPlace)) continue;
            place_ = place.name;
            at.place = place_;
            break;
        }
        return at;
    }

    void ask(IPlayer& player, const std::string& text) {
        if (text.empty()) {
            PlayerTasks::fail(player, "Escribe tu pregunta: /duda ¿dónde se pesca?");
            return;
        }
        const auto now = Time::now();
        const auto last = asked_.find(player.getID());
        if (last != asked_.end() && now - last->second < kBetweenQuestions) {
            PlayerTasks::fail(player, "Espera unos segundos antes de preguntar otra vez.");
            return;
        }
        asked_[player.getID()] = now;
        muted_.erase(player.getID());  // whoever asks wants to read the answers

        const StringView name = player.getName();
        const std::string line = "[Duda] " + std::string(name.data(), name.size()) + " (" +
                                 std::to_string(player.getID()) + "): " + text;
        int heard = 0;
        for (IPlayer* other : tasks_.core.getPlayers().players()) {
            if (!tasks_.inWorld(other->getID()) || muted_.count(other->getID())) continue;
            PlayerTasks::say(*other, line, rp::domain::theme::kGold);
            if (other != &player) ++heard;
        }
        if (!heard) PlayerTasks::say(player, "Ahora no hay nadie que pueda responder. Prueba /ayuda.");
    }

    void toggle(IPlayer& player) {
        const bool hide = muted_.insert(player.getID()).second;
        if (!hide) muted_.erase(player.getID());
        PlayerTasks::say(player, hide ? "Ya no verás las dudas. /dudas para volver a verlas."
                                      : "Vuelves a ver las dudas.");
    }

    PlayerTasks& tasks_;
    Doors& doors_;
    Gps& gps_;
    PersonalWindow& personal_;
    std::unordered_map<int, TimePoint> asked_;
    std::unordered_set<int> muted_;
    std::string place_;  // keeps the name the surroundings point at
};

}  // namespace rp::features
