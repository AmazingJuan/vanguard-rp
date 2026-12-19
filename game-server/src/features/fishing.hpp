#pragma once

#include <sdk.hpp>

#include <chrono>
#include <random>
#include <string>
#include <unordered_map>

#include "domain/fishing.hpp"
#include "features/feature.hpp"
#include "features/gps.hpp"
#include "features/hud.hpp"
#include "features/interaction.hpp"
#include "features/progress.hpp"
#include "features/proximity.hpp"
#include "infrastructure/job_gateway.hpp"

namespace rp::features {

/// Fishing at the pier: cast, wait for the bite and press space in time.
class Fishing final : public Feature, public PlayerChangeEventHandler, public PlayerTextEventHandler {
public:
    Fishing(PlayerTasks& tasks, rp::infrastructure::JobGateway& jobs, Interaction& interaction, Hud& hud, Gps& gps)
        : tasks_(tasks), jobs_(jobs), interaction_(interaction), hud_(hud), gps_(gps) {}

    void attach() override {
        tasks_.core.getPlayers().getPlayerChangeDispatcher().addEventHandler(this);
        tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
        interaction_.add([this](IPlayer& player, rp::core::SessionTicket, std::vector<Option>& options) {
            if (atPier(player)) {
                options.push_back({"Pescar", [this](IPlayer& p, rp::core::SessionTicket t) { cast(p, t); }});
            }
        });
        gps_.add([](std::vector<Place>& places) { places.push_back({"Muelle de pesca", kPier}); });
    }

    void detach() override {
        tasks_.core.getPlayers().getPlayerChangeDispatcher().removeEventHandler(this);
        tasks_.core.getPlayers().getPlayerTextDispatcher().removeEventHandler(this);
    }

    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override { casts_.erase(player.getID()); }

    void onTick(TimePoint now) override {
        for (auto it = casts_.begin(); it != casts_.end();) {
            IPlayer* player = tasks_.core.getPlayers().get(it->first);
            Line& line = it->second;
            if (!player || !tasks_.sessions.find(line.ticket)) {
                it = casts_.erase(it);
                continue;
            }
            const auto step = line.cast.at(now);
            if (!within(player->getPosition(), line.from, 2.5f) || player->getState() != PlayerState_OnFoot) {
                PlayerTasks::say(*player, "Recogiste el sedal.");
                it = casts_.erase(it);
                continue;
            }
            if (step == rp::domain::Cast::Step::Lost) {
                hud_.notice(*player, "Se escapó...");
                it = casts_.erase(it);
                continue;
            }
            if (step == rp::domain::Cast::Step::Bite && !line.warned) {
                line.warned = true;
                hud_.notice(*player, "¡Pica! Pulsa ESPACIO");
                player->playSound(1056, {0.0f, 0.0f, 0.0f});
            }
            ++it;
        }
    }

    void onPlayerKeyStateChange(IPlayer& player, uint32_t newKeys, uint32_t oldKeys) override {
        const bool pressed = (newKeys & Key::SPRINT) && !(oldKeys & Key::SPRINT);
        const auto it = casts_.find(player.getID());
        if (!pressed || it == casts_.end()) return;
        const Line line = it->second;
        casts_.erase(it);
        if (line.cast.at(Time::now()) == rp::domain::Cast::Step::Bite) reel(player, line.ticket);
        else hud_.notice(player, "Tiraste antes de tiempo");
    }

    bool onPlayerCommandText(IPlayer& player, StringView message) override {
        if (std::string_view(message.data(), message.size()) != "/pescar") return false;
        const auto ticket = tasks_.inWorld(player.getID());
        if (!ticket) return true;
        if (atPier(player)) cast(player, *ticket);
        else PlayerTasks::fail(player, "Aquí no hay dónde pescar: busca el muelle en /gps.");
        return true;
    }

private:
    // Must match FISHING_SPOT in the backend, which is what really checks it.
    inline static const Vector3 kPier{370.0f, -2070.0f, 7.8f};
    static constexpr float kPierRadius = 60.0f;

    struct Line {
        rp::core::SessionTicket ticket;
        rp::domain::Cast cast;
        Vector3 from;
        bool warned = false;
    };

    static bool atPier(IPlayer& player) {
        return !player.getInterior() && !player.getVirtualWorld() &&
               within(player.getPosition(), kPier, kPierRadius) && player.getState() == PlayerState_OnFoot;
    }

    void cast(IPlayer& player, rp::core::SessionTicket ticket) {
        if (!atPier(player)) return;
        if (casts_.count(player.getID())) {
            PlayerTasks::say(player, "Ya tienes el sedal en el agua.");
            return;
        }
        const auto wait = std::chrono::milliseconds(std::uniform_int_distribution<int>(3000, 9000)(random_));
        casts_[player.getID()] = {ticket, rp::domain::Cast(Time::now(), wait), player.getPosition()};
        PlayerTasks::say(player, "Lanzas el sedal. Cuando pique, pulsa ESPACIO.");
    }

    /// The reaction was in time; the backend says what was on the hook.
    void reel(IPlayer& player, rp::core::SessionTicket ticket) {
        const auto* session = tasks_.sessions.find(ticket);
        if (!session) return;
        const Vector3 at = player.getPosition();
        tasks_.run(ticket,
            [this, who = rp::domain::Credentials{session->accountId(), session->sessionToken()},
             character = session->characterId(), position = rp::infrastructure::Position{at.x, at.y, at.z}] {
                return jobs_.fish(who, character, position);
            },
            [this](IPlayer& p, rp::core::SessionTicket, rp::jobs::CatchResponse caught) {
                if (caught.status() != rp::common::STATUS_CODE_OK) {
                    PlayerTasks::fail(p, caught.message() + ".");
                    return;
                }
                showCash(p, caught.cash());
                hud_.notice(p, caught.item_name().empty() ? "El anzuelo salió vacío"
                                                          : "Pescaste: " + caught.item_name());
                if (!caught.announce().empty()) PlayerTasks::say(p, caught.announce());
                announce(p, caught.progress());
            });
    }

    PlayerTasks& tasks_;
    rp::infrastructure::JobGateway& jobs_;
    Interaction& interaction_;
    Hud& hud_;
    Gps& gps_;
    std::unordered_map<int, Line> casts_;
    std::mt19937 random_{std::random_device{}()};
};

}  // namespace rp::features
