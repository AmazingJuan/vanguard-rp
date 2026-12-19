#pragma once

#include <sdk.hpp>

#include <algorithm>
#include <string>
#include <vector>

#include "domain/board_text.hpp"
#include "domain/layout.hpp"
#include "domain/theme.hpp"
#include "features/feature.hpp"
#include "features/gps.hpp"
#include "features/interaction.hpp"
#include "features/panels.hpp"
#include "features/player_tasks.hpp"
#include "features/progress.hpp"
#include "infrastructure/board_gateway.hpp"

namespace rp::features {

namespace theme = rp::domain::theme;

/// "What do I do now?": level and streak, the day's three errands with who asks
/// for them, what is worth doing now and the city's goal of the week. Choosing an
/// errand or a proposal marks it on the radar. It only draws its own window: the
/// lines of the HUD belong to the guide and to the GPS.
class Board final : public Feature, public PlayerTextEventHandler {
public:
    Board(PlayerTasks& tasks, rp::infrastructure::BoardGateway& board, Panels& panels, Gps& gps,
          Interaction& interaction)
        : tasks_(tasks), board_(board), panels_(panels), gps_(gps), interaction_(interaction) {}

    void attach() override {
        tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
        interaction_.addFirst([this](IPlayer&, rp::core::SessionTicket, std::vector<Option>& options) {
            options.push_back({"Tablón: ¿qué hago ahora?",
                               [this](IPlayer& p, rp::core::SessionTicket t) { open(p, t); }, rp::domain::Role::General});
        });
    }

    void detach() override {
        tasks_.core.getPlayers().getPlayerTextDispatcher().removeEventHandler(this);
    }

    bool onPlayerCommandText(IPlayer& player, StringView message) override {
        if (std::string_view(message.data(), message.size()) != "/tablon") return false;
        if (const auto ticket = tasks_.inWorld(player.getID())) open(player, *ticket);
        return true;
    }

private:
    using Rect = rp::domain::Rect;


    void open(IPlayer& player, rp::core::SessionTicket ticket) {
        const auto* session = tasks_.sessions.find(ticket);
        if (!session) return;
        tasks_.run(ticket,
            [this, who = rp::domain::Credentials{session->accountId(), session->sessionToken()},
             character = session->characterId(), at = player.getPosition()] { return board_.get(who, character, at.x, at.y, at.z); },
            [this](IPlayer& p, rp::core::SessionTicket, rp::board::BoardResponse board) {
                if (board.status() != rp::common::STATUS_CODE_OK) {
                    PlayerTasks::fail(p, board.message() + ".");
                    return;
                }
                show(p, board);
            });
    }

    void mark(IPlayer& player, const std::string& name, const rp::common::Vector3& at) {
        panels_.close(player);
        gps_.guideTo(player, {name, {at.x(), at.y(), at.z()}});
        PlayerTasks::say(player, "Marcado en el radar: " + name + ".");
    }

    void claim(IPlayer& player, rp::core::SessionTicket ticket) {
        const auto* session = tasks_.sessions.find(ticket);
        if (!session) return;
        tasks_.run(ticket,
            [this, who = rp::domain::Credentials{session->accountId(), session->sessionToken()},
             character = session->characterId()] { return board_.claimGoal(who, character); },
            [this](IPlayer& p, rp::core::SessionTicket, rp::board::ClaimGoalResponse paid) {
                panels_.close(p);
                if (paid.status() != rp::common::STATUS_CODE_OK) {
                    PlayerTasks::fail(p, paid.message() + ".");
                    return;
                }
                showCash(p, paid.cash());
                announce(p, paid.progress());
            });
        (void)player;
    }

    /// A thin bar: `percent` of `w`, never less than a pixel when there is something.
    static void bar(Panels::Canvas& canvas, float x, float y, float w, int percent, std::uint32_t colour) {
        canvas.box({x, y, w, 4.0f}, theme::kPanel);
        if (percent > 0) canvas.box({x, y, std::max(1.0f, w * static_cast<float>(std::min(percent, 100)) / 100.0f), 4.0f}, colour);
    }

    void show(IPlayer& player, const rp::board::BoardResponse& board) {
        const Rect b = rp::domain::screen::kBoard;
        const Click nothing = [](IPlayer&, rp::core::SessionTicket) {};
        panels_.show(player, [&](Panels::Canvas& canvas) {
            canvas.window(b, "Tablón", [this](IPlayer& p, rp::core::SessionTicket) { panels_.close(p); });

            // Level, streak, the city's clock.
            std::string level = "Nivel " + std::to_string(board.level());
            if (!board.title().empty()) level += "  " + board.title();
            canvas.heading({b.x + 8.0f, b.y + 25.0f}, theme::fit(level, 26), 0.95f, theme::kText);
            const std::string streak = rp::domain::streakText(board.streak_days(), board.streak_percent());
            const std::string sky = board.clock() + "  " + rp::domain::skyText(board.weather(), board.weather_next());
            if (canvas.graphic()) {
                canvas.text({b.x + 190.0f, b.y + 26.0f}, theme::fit(streak, 24), 0.85f, theme::kGold);
                canvas.text({b.x + b.w - 8.0f, b.y + 26.0f}, theme::fit(sky, 34), 0.85f, theme::kMuted,
                            TextDrawAlignment_Right);
                bar(canvas, b.x + 8.0f, b.y + 40.0f, 140.0f, board.xp_percent(), theme::kGold);
                canvas.text({b.x + 156.0f, b.y + 38.0f}, theme::fit(board.weather_hint(), 50), 0.8f, theme::kMuted);
            } else {
                canvas.row(streak.empty() ? "Racha: ninguna" : streak, nothing);
                canvas.row(sky + (board.weather_hint().empty() ? "" : "  -  " + board.weather_hint()), nothing);
            }

            // The three errands.
            constexpr float kCardW = 140.0f, kCardH = 86.0f, kGap = 6.0f;
            for (int i = 0; i < board.errands_size(); ++i) {
                const auto& e = board.errands(i);
                const float x = b.x + 8.0f + static_cast<float>(i) * (kCardW + kGap);
                const float y = b.y + 50.0f;
                const bool hasPlace = !e.place().empty();
                const Click go = hasPlace ? Click([this, name = e.place(), at = e.position()](IPlayer& p, rp::core::SessionTicket) {
                                     mark(p, name, at);
                                 })
                                          : nothing;
                const std::string row = rp::domain::errandRow(e.neighbour(), e.title(), e.step(), e.percent(), e.pay(), e.paid());
                canvas.box({x, y, kCardW, kCardH}, theme::kCard);
                canvas.model({x + 4.0f, y + 4.0f, 32.0f, 32.0f}, e.skin(), theme::kPanel, row, go);
                canvas.text({x + 40.0f, y + 5.0f}, theme::fit(e.neighbour(), rp::domain::board::kNameChars), 0.8f, theme::kMuted);
                canvas.text({x + 40.0f, y + 17.0f}, theme::fit(e.title(), rp::domain::board::kTitleChars), 0.8f, e.paid() ? theme::kMuted : theme::kText);
                if (e.paid()) {
                    canvas.text({x + 6.0f, y + 42.0f}, "Hecho", 0.9f, theme::kGood);
                    canvas.text({x + kCardW - 6.0f, y + 68.0f}, "+" + rp::domain::money(e.pay()), 0.9f, theme::kGood,
                                TextDrawAlignment_Right);
                } else {
                    float line = y + 40.0f;
                    for (const auto& part : rp::domain::wrap(e.step(), rp::domain::board::kStepChars)) {
                        canvas.text({x + 6.0f, line}, part, 0.8f, theme::kText);
                        line += 9.0f;
                    }
                    if (!e.hint().empty()) canvas.text({x + 6.0f, y + 59.0f}, theme::fit(e.hint(), rp::domain::board::kStepChars), 0.75f, theme::kGold);
                    canvas.text({x + 6.0f, y + 68.0f}, rp::domain::stepText(e.step_index(), e.steps()), 0.75f, theme::kMuted);
                    canvas.text({x + kCardW - 6.0f, y + 68.0f}, rp::domain::money(e.pay()), 0.9f, theme::kGold,
                                TextDrawAlignment_Right);
                }
                bar(canvas, x + 6.0f, y + 80.0f, kCardW - 12.0f, e.percent(), e.paid() ? theme::kGood : theme::kGold);
            }

            // What is worth doing now.
            const float below = b.y + 142.0f;
            canvas.text({b.x + 8.0f, below}, "Qué hacer ahora", 0.85f, theme::kMuted);
            float at = below + 11.0f;
            int shown = 0;
            for (const auto& proposal : board.proposals()) {
                if (shown++ == 3) break;
                const std::string reason = proposal.reason().empty() ? "" : "  (" + proposal.reason() + ")";
                canvas.line({b.x + 4.0f, at, 258.0f, 15.0f}, theme::fit(proposal.text() + reason, rp::domain::board::kProposalChars),
                            [this, name = proposal.place(), pos = proposal.position()](IPlayer& p, rp::core::SessionTicket) {
                                mark(p, name, pos);
                            });
                if (canvas.graphic()) {
                    canvas.text({b.x + 260.0f, at + 4.0f}, rp::domain::proposalMeta(proposal.metres(), proposal.pay()), 0.75f,
                                theme::kMuted, TextDrawAlignment_Right);
                }
                at += 17.0f;
            }

            // The goal of the week.
            const auto& goal = board.goal();
            const float gx = b.x + 266.0f, gw = 174.0f;
            if (canvas.graphic()) {
                canvas.box({gx, below, gw, 66.0f}, theme::kCard);
                canvas.text({gx + 6.0f, below + 4.0f}, theme::fit(goal.title(), 26), 0.8f, theme::kText);
                bar(canvas, gx + 6.0f, below + 17.0f, gw - 12.0f,
                    goal.target() > 0 ? goal.city() * 100 / goal.target() : 0, goal.city() >= goal.target() ? theme::kGood : theme::kGold);
                canvas.text({gx + 6.0f, below + 24.0f},
                            rp::domain::goalProgress(goal.city(), goal.target()) + "   tu parte: " + std::to_string(goal.mine()),
                            0.75f, theme::kMuted);
                canvas.text({gx + 6.0f, below + 34.0f},
                            goal.claimed() ? "Ya cobraste esta semana"
                                           : "Quedan " + std::to_string(goal.days_left()) + (goal.days_left() == 1 ? " día" : " días") +
                                                 "; aporta " + std::to_string(goal.minimum()) + " o más",
                            0.75f, theme::kMuted);
                if (goal.can_claim()) {
                    canvas.button({gx + 6.0f, below + 46.0f, gw - 12.0f, 16.0f}, "COBRAR  " + rp::domain::money(goal.pay()),
                                  theme::kGold, theme::kPanel,
                                  [this](IPlayer& p, rp::core::SessionTicket t) { claim(p, t); });
                }
            } else {
                canvas.row("Meta de la semana: " + goal.title() + " - " + rp::domain::goalProgress(goal.city(), goal.target()) +
                               " (tu parte: " + std::to_string(goal.mine()) + ")",
                           nothing);
                if (goal.can_claim()) {
                    canvas.row("Cobrar la meta: " + rp::domain::money(goal.pay()),
                               [this](IPlayer& p, rp::core::SessionTicket t) { claim(p, t); });
                }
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
