#pragma once

#include <sdk.hpp>

#include <chrono>
#include <string>
#include <unordered_map>
#include <unordered_set>

#include "domain/help.hpp"
#include "features/doors.hpp"
#include "features/feature.hpp"
#include "features/gps.hpp"
#include "features/interaction.hpp"
#include "features/player_tasks.hpp"
#include "features/proximity.hpp"

namespace rp::features {

/// /ayuda says what can be done where you are; /duda asks everyone.
class Help final : public Feature, public PlayerTextEventHandler {
public:
    Help(PlayerTasks& tasks, Doors& doors, Gps& gps, Interaction& interaction)
        : tasks_(tasks), doors_(doors), gps_(gps), interaction_(interaction) {}

    void attach() override {
        tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
        interaction_.add([this](IPlayer&, rp::core::SessionTicket, std::vector<Option>& options) {
            options.push_back({"Ayuda", [this](IPlayer& p, rp::core::SessionTicket) { help(p); }, rp::domain::Role::General});
        });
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
        else help(player);
        return true;
    }

private:
    static constexpr std::chrono::seconds kBetweenQuestions{15};
    static constexpr float kNearPlace = 40.0f;

    void help(IPlayer& player) {
        namespace theme = rp::domain::theme;
        PlayerTasks::say(player, std::string(rp::domain::tipFor(around(player))), theme::kGold);
        PlayerTasks::say(player, "Teclas: Y (toque) puertas, hablar y recoger; apunta a alguien y Y: acciones con esa persona; Y (mantener) más opciones; N mochila; F puertas.");
        PlayerTasks::say(player, "Los trabajos y las tiendas se abren al pisar su icono. /tablon, /gps, /guia, /reglas, /bug");
        PlayerTasks::say(player, "Chat: /me /do /b (fuera de rol) /g /s. Preguntar a todos: /duda texto",
                         theme::kMuted);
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
    Interaction& interaction_;
    std::unordered_map<int, TimePoint> asked_;
    std::unordered_set<int> muted_;
    std::string place_;  // keeps the name the surroundings point at
};

}  // namespace rp::features
