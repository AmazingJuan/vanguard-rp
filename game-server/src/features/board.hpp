#pragma once

#include <sdk.hpp>

#include <string>

#include "domain/board_text.hpp"
#include "domain/theme.hpp"
#include "features/feature.hpp"
#include "features/gps.hpp"
#include "features/interaction.hpp"
#include "features/panels.hpp"
#include "features/player_tasks.hpp"
#include "infrastructure/board_gateway.hpp"

namespace rp::features {

/// "What do I do now?": the level, the day's missions and a few places worth going
/// to. Choosing one marks it on the radar. It only draws its own window: the lines
/// of the HUD belong to the guide and to the GPS.
class Board final : public Feature, public PlayerTextEventHandler {
public:
    Board(PlayerTasks& tasks, rp::infrastructure::BoardGateway& board, Panels& panels, Gps& gps,
          Interaction& interaction)
        : tasks_(tasks), board_(board), panels_(panels), gps_(gps), interaction_(interaction) {}

    void attach() override {
        tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
        interaction_.addFirst([this](IPlayer&, rp::core::SessionTicket, std::vector<Option>& options) {
            options.push_back({"Tablón: ¿qué hago ahora?",
                               [this](IPlayer&, rp::core::SessionTicket t) { open(t); }, true});
        });
    }

    void detach() override {
        tasks_.core.getPlayers().getPlayerTextDispatcher().removeEventHandler(this);
    }

    bool onPlayerCommandText(IPlayer& player, StringView message) override {
        if (std::string_view(message.data(), message.size()) != "/tablon") return false;
        if (const auto ticket = tasks_.inWorld(player.getID())) open(*ticket);
        return true;
    }

private:
    void open(rp::core::SessionTicket ticket) {
        const auto* session = tasks_.sessions.find(ticket);
        if (!session) return;
        tasks_.run(ticket,
            [this, who = rp::domain::Credentials{session->accountId(), session->sessionToken()},
             character = session->characterId()] { return board_.get(who, character); },
            [this](IPlayer& p, rp::core::SessionTicket, rp::board::BoardResponse board) {
                if (board.status() != rp::common::STATUS_CODE_OK) {
                    PlayerTasks::fail(p, board.message() + ".");
                    return;
                }
                show(p, board);
            });
    }

    void show(IPlayer& player, const rp::board::BoardResponse& board) {
        namespace theme = rp::domain::theme;
        constexpr float x = 180.0f, y = 70.0f, w = 280.0f, row = 19.0f;
        const auto missions = static_cast<float>(board.missions_size());
        const auto proposals = static_cast<float>(board.proposals_size());
        const float h = 54.0f + missions * row + (missions > 0.0f ? row : 0.0f) + 12.0f + proposals * row + 8.0f;
        panels_.show(player, [&](Panels::Canvas& canvas) {
            canvas.window({x, y, w, h}, "Tablón", [this](IPlayer& p, rp::core::SessionTicket) { panels_.close(p); });
            std::string level = "Nivel " + std::to_string(board.level());
            if (board.xp_to_next() > 0) level += "  (faltan " + std::to_string(board.xp_to_next()) + " de experiencia)";
            canvas.heading({x + 8.0f, y + 26.0f}, level, 1.0f, theme::kText);
            float at = y + 42.0f;
            canvas.text({x + 8.0f, at}, "Misiones de hoy", 0.9f, theme::kMuted);
            at += 12.0f;
            const Click nothing = [](IPlayer&, rp::core::SessionTicket) {};
            for (const auto& m : board.missions()) {
                canvas.line({x + 4.0f, at, w - 8.0f, row - 2.0f},
                            theme::fit(rp::domain::missionLine(m.name(), m.done(), m.target(), m.reward(), m.paid()), 46),
                            nothing);
                at += row;
            }
            if (board.missions_size()) {
                const std::string bonus = board.bonus_paid() ? "Las tres: hecho" : "Las tres: +$" + std::to_string(board.bonus());
                canvas.text({x + 8.0f, at + 3.0f}, bonus, 0.9f, theme::kGold);
                at += row;
            }
            canvas.text({x + 8.0f, at + 2.0f}, "Qué hacer ahora", 0.9f, theme::kMuted);
            at += 12.0f;
            for (const auto& proposal : board.proposals()) {
                const Place place{proposal.place(),
                                  {proposal.position().x(), proposal.position().y(), proposal.position().z()}};
                canvas.line({x + 4.0f, at, w - 8.0f, row - 2.0f}, theme::fit(proposal.text(), 46),
                            [this, place](IPlayer& p, rp::core::SessionTicket) {
                                panels_.close(p);
                                gps_.guideTo(p, place);
                                PlayerTasks::say(p, "Marcado en el radar: " + place.name + ".");
                            });
                at += row;
            }
        });
    }

    PlayerTasks& tasks_;
    rp::infrastructure::BoardGateway& board_;
    Panels& panels_;
    Gps& gps_;
    Interaction& interaction_;
};

}  // namespace rp::features
