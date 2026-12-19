#pragma once

#include <sdk.hpp>

#include <string>
#include <utility>
#include <vector>

#include "domain/moderation_command.hpp"
#include "features/dialogs.hpp"
#include "features/feature.hpp"
#include "features/interaction.hpp"
#include "features/player_tasks.hpp"
#include "features/proximity.hpp"
#include "features/staff_commands.hpp"
#include "infrastructure/moderation_gateway.hpp"

namespace rp::features {

/// Reports from players, and the staff tools to deal with them without leaving the game.
class Moderation final : public Feature, public PlayerTextEventHandler {
public:
    Moderation(PlayerTasks& tasks, rp::infrastructure::ModerationGateway& moderation, Dialogs& dialogs,
               Interaction& interaction, StaffCommands& staff)
        : tasks_(tasks), moderation_(moderation), dialogs_(dialogs), interaction_(interaction), staff_(staff) {}

    void attach() override {
        tasks_.core.getPlayers().getPlayerTextDispatcher().addEventHandler(this);
        interaction_.add([this](IPlayer& player, rp::core::SessionTicket, std::vector<Option>& options) {
            for (const auto& other : neighbours(tasks_, player)) {
                options.push_back({"Reportar a " + other.name,
                                   [this, other](IPlayer& p, rp::core::SessionTicket) { askReason(p, other); }});
            }
        });
    }

    void detach() override {
        tasks_.core.getPlayers().getPlayerTextDispatcher().removeEventHandler(this);
    }

    /// Someone entered the world: the staff hears about it if they are being watched.
    void arrived(rp::core::SessionTicket ticket) {
        send(ticket, &Stub::Arrived, request(ticket), false);
    }

    bool onPlayerCommandText(IPlayer& player, StringView message) override {
        const auto command = rp::domain::parseModerationCommand({message.data(), message.size()});
        if (!command) return false;
        const auto ticket = tasks_.inWorld(player.getID());
        if (!ticket) return true;
        if (!command->complete) {
            PlayerTasks::say(player,
                             "Uso: /reportar id motivo, /vigilar nombre motivo, /historial nombre, "
                             "/bannick nombre horas motivo, /desban nombre, /rango nombre nivel, /bug texto");
            return true;
        }
        using A = rp::domain::ModerationAction;
        auto r = request(*ticket);
        r.set_name(std::string(command->name));
        r.set_reason(rp::domain::clientToUtf8(command->reason));
        r.set_number(command->number);
        switch (command->action) {
            case A::Report: {
                const auto target = tasks_.inWorld(command->number);
                if (!target) PlayerTasks::fail(player, "No hay nadie con ese id.");
                else report(*ticket, *target, r.reason());
                break;
            }
            case A::Reports: showReports(*ticket); break;
            case A::Bug: send(*ticket, &Stub::Bug, r); break;
            case A::Bugs: send(*ticket, &Stub::Bugs, r); break;
            case A::Rules: rules(player); break;
            case A::Watch: send(*ticket, &Stub::Watch, r); break;
            case A::Unwatch: send(*ticket, &Stub::Unwatch, r); break;
            case A::Watchlist: send(*ticket, &Stub::Watchlist, r); break;
            case A::History: send(*ticket, &Stub::History, r); break;
            case A::Ban: send(*ticket, &Stub::Ban, r); break;
            case A::Unban: send(*ticket, &Stub::Unban, r); break;
            case A::Rank: send(*ticket, &Stub::SetStaffLevel, r); break;
        }
        return true;
    }

private:
    static void rules(IPlayer& player) {
        static constexpr const char* kRules[] = {
            "1. Actúa como tu personaje: lo de fuera del juego va en /b.",
            "2. No mates ni ataques sin un motivo dentro de la historia.",
            "3. Valora tu vida: con un arma delante, nadie se hace el héroe.",
            "4. No uses lo que tu personaje no puede saber.",
            "5. Sin insultos fuera de rol, acoso ni discriminación.",
            "6. Sin trampas ni aprovechar fallos: repórtalos con /bug.",
            "7. ¿Alguien no cumple? /reportar id motivo, sin discutir en el chat.",
        };
        PlayerTasks::say(player, "Reglas de la ciudad", rp::domain::theme::kGold);
        for (const char* rule : kRules) PlayerTasks::say(player, rule);
    }

    using Gateway = rp::infrastructure::ModerationGateway;
    using Stub = Gateway::Stub;

    Gateway::Request request(rp::core::SessionTicket ticket) {
        const auto* s = tasks_.sessions.find(ticket);
        return Gateway::request({s->accountId(), s->sessionToken()}, s->characterId());
    }

    /// Sends a request and shows whatever comes back: lines here, a notice to the staff.
    void send(rp::core::SessionTicket ticket, Gateway::Method method, Gateway::Request r, bool typed = true) {
        tasks_.run(ticket,
            [this, method, r = std::move(r)] { return moderation_.call(method, r); },
            [this, typed](IPlayer& p, rp::core::SessionTicket, Gateway::Response result) {
                if (result.status() != rp::common::STATUS_CODE_OK) {
                    if (typed) PlayerTasks::fail(p, result.message() + ".");
                    return;
                }
                for (const auto& line : result.lines()) PlayerTasks::say(p, line);
                if (typed && result.lines().empty()) PlayerTasks::say(p, "Hecho.");
                if (!result.notice().empty()) {
                    tasks_.tell({result.staff_account_ids().begin(), result.staff_account_ids().end()},
                                result.notice());
                }
            });
    }

    void askReason(IPlayer& player, const Neighbour& other) {
        dialogs_.input(player, "Reportar", "¿Qué hizo " + other.name + "?",
                       [this, other](IPlayer& p, rp::core::SessionTicket t, const DialogReply& reply) {
                           if (!tasks_.sessions.find(other.ticket)) {
                               PlayerTasks::fail(p, "Esa persona ya se desconectó.");
                               return;
                           }
                           report(t, other.ticket, reply.text);
                       });
    }

    void report(rp::core::SessionTicket reporter, rp::core::SessionTicket target, const std::string& reason) {
        auto r = request(reporter);
        r.set_target_character_id(tasks_.sessions.find(target)->characterId());
        r.set_reason(reason);
        send(reporter, &Stub::Report, std::move(r));
    }

    void showReports(rp::core::SessionTicket ticket) {
        tasks_.run(ticket,
            [this, r = request(ticket)] { return moderation_.openReports(r); },
            [this](IPlayer& p, rp::core::SessionTicket, rp::moderation::ReportsResponse result) {
                if (result.status() != rp::common::STATUS_CODE_OK) {
                    PlayerTasks::fail(p, result.message() + ".");
                    return;
                }
                if (result.reports().empty()) {
                    PlayerTasks::say(p, "No hay reportes abiertos.");
                    return;
                }
                std::vector<rp::moderation::Report> reports(result.reports().begin(), result.reports().end());
                std::vector<std::string> rows;
                for (const auto& r : reports) rows.push_back(r.target() + ": " + r.reason());
                dialogs_.list(p, "Reportes", rows,
                              [this, reports](IPlayer& who, rp::core::SessionTicket, const DialogReply& reply) {
                                  if (reply.item >= 0 && static_cast<std::size_t>(reply.item) < reports.size()) {
                                      handle(who, reports[reply.item]);
                                  }
                              });
            });
    }

    void handle(IPlayer& player, const rp::moderation::Report& report) {
        PlayerTasks::say(player, "#" + std::to_string(report.id()) + " de " + report.reporter() + " sobre " +
                                     report.target() + " (hace " + std::to_string(report.minutes_ago()) +
                                     " min): " + report.reason());
        dialogs_.list(player, report.target(), {"Ir a su lado", "Observar", "Cerrar el reporte"},
                      [this, report](IPlayer& p, rp::core::SessionTicket t, const DialogReply& reply) {
                          if (reply.item == 2) {
                              auto r = request(t);
                              r.set_number(report.id());
                              send(t, &Stub::CloseReport, std::move(r));
                              return;
                          }
                          std::optional<rp::core::SessionTicket> target;
                          tasks_.sessions.forEach([&](rp::core::SessionTicket ticket, rp::core::PlayerSession& s) {
                              if (s.characterId() == report.target_character_id()) target = ticket;
                          });
                          if (!target) {
                              PlayerTasks::fail(p, "Ya no está conectado. Mira /historial.");
                              return;
                          }
                          staff_.perform(t, reply.item == 0 ? rp::domain::StaffAction::Goto
                                                            : rp::domain::StaffAction::Spectate,
                                         *target);
                      });
    }

    PlayerTasks& tasks_;
    rp::infrastructure::ModerationGateway& moderation_;
    Dialogs& dialogs_;
    Interaction& interaction_;
    StaffCommands& staff_;
};

}  // namespace rp::features
