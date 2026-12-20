#include "features/work.hpp"

#include <Server/Components/TextDraws/textdraws.hpp>

#include <algorithm>
#include <cmath>

#include "common/types.pb.h"
#include "core/player_session.hpp"
#include "domain/layout.hpp"
#include "domain/spot.hpp"
#include "domain/theme.hpp"
#include "features/dialogs.hpp"
#include "features/gps.hpp"
#include "features/hud.hpp"
#include "features/interaction.hpp"
#include "features/panels.hpp"
#include "features/player_tasks.hpp"
#include "features/progress.hpp"
#include "features/proximity.hpp"
#include "features/roleplay_chat.hpp"
#include "features/spots.hpp"

namespace rp::features {

namespace theme = rp::domain::theme;
using rp::common::STATUS_CODE_ALREADY_EXISTS;
using rp::common::STATUS_CODE_NOT_FOUND;
using rp::common::STATUS_CODE_OK;

namespace {

constexpr std::chrono::milliseconds kLook{250};
constexpr std::chrono::seconds kAnswer{15};  // longer than any backend call is let to take
constexpr std::chrono::seconds kRetry{4};
constexpr std::chrono::seconds kReminder{12};
constexpr std::chrono::seconds kThrow{3};
constexpr std::chrono::seconds kEmpty{2};
constexpr std::chrono::seconds kKeep{8};
constexpr std::chrono::seconds kHint{12};  // what to do at a stop: time to park and get off
constexpr std::chrono::seconds kNext{7};
constexpr float kStill = 0.03f;  // the game's own units, about 5 km/h

std::string nameOf(IPlayer& player) {
    const StringView raw = player.getName();
    std::string name(raw.data(), raw.size());
    std::replace(name.begin(), name.end(), '_', ' ');
    return name;
}

Vector3 vectorOf(const rp::common::Vector3& v) { return {v.x(), v.y(), v.z()}; }

/// Over the ground: stops are roughly placed, and their height may be a little off.
float flat(const Vector3& a, const Vector3& b) { return std::hypot(a.x - b.x, a.y - b.y); }

std::string whereTo(const rp::work::Run& run) {
    return rp::domain::stopName(run.stop(), run.stops(), run.destination(), run.returning());
}

rp::domain::WorkWords wordsOf(const rp::work::Run& run) {
    return rp::domain::workWords(run.kind(), run.on_foot(), run.returning());
}

std::int64_t millis(TimePoint at) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(at.time_since_epoch()).count();
}

}  // namespace

Work::Work(PlayerTasks& tasks, rp::infrastructure::WorkGateway& work, IVehiclesComponent*& vehicles, Spots& spots,
           Interaction& interaction, Dialogs& dialogs, Hud& hud, Gps& gps, Panels& panels, RoleplayChat& chat)
    : tasks_(tasks), work_(work), vehicles_(vehicles), spots_(spots), interaction_(interaction), dialogs_(dialogs),
      hud_(hud), gps_(gps), panels_(panels), chat_(chat) {}

void Work::attach() {
    spots_.set("work", {{rp::domain::spotText("Central de trabajo", "[F] Ver trabajos"), kCentre, 0, 0, 1239, 20.0f,
                         rp::domain::kSpotRadius, "Ver trabajos",
                         [this](IPlayer& p, Ticket t) { openCentre(p, t); }}});
    interaction_.add([this](IPlayer& player, Ticket, std::vector<Option>& options) {
        const Crew* crew = crewOf(player.getID());
        if (!crew) return;
        options.push_back({crew->run.name() + ": marcar la parada", [this](IPlayer& p, Ticket) { mark(p); }});
        options.push_back({crew->run.name() + ": dejarlo", [this](IPlayer& p, Ticket) { askToLeave(p); }});
    });
    gps_.add([](std::vector<Place>& places) { places.push_back({"Central de trabajo", kCentre, 1220}); });  // cardboardbox2
}

void Work::onLeave(IPlayer& player, const rp::core::PlayerSession&) {
    lobby_.erase(player.getID());
    remove(player.getID());
}

bool Work::outdoors(IPlayer& player) { return !player.getInterior() && !player.getVirtualWorld(); }

bool Work::atCentre(IPlayer& player) const { return outdoors(player) && within(player.getPosition(), kCentre, 6.0f); }

std::optional<rp::infrastructure::Worker> Work::worker(IPlayer& player, Ticket ticket) {
    const auto* session = tasks_.sessions.find(ticket);
    if (!session) return std::nullopt;
    const Vector3 at = player.getPosition();
    return rp::infrastructure::Worker{{session->accountId(), session->sessionToken()}, session->characterId(),
                                      {at.x, at.y, at.z}};
}

Work::Crew* Work::crewOf(int playerId) {
    const auto it = runOf_.find(playerId);
    if (it == runOf_.end()) return nullptr;
    const auto crew = crews_.find(it->second);
    return crew == crews_.end() ? nullptr : &crew->second;
}

std::optional<Work::Strip> Work::strip(IPlayer& player) {
    const Crew* crew = crewOf(player.getID());
    if (!crew) return std::nullopt;
    const int metres = static_cast<int>(flat(player.getPosition(), vectorOf(crew->run.position())));
    return Strip{"En ruta: " + crew->run.name(),
                 whereTo(crew->run) +
                     (outdoors(player) ? "  -  " + rp::domain::distanceText(metres) : ""),
                 [this](IPlayer& p, Ticket) { mark(p); }, [this](IPlayer& p, Ticket) { askToLeave(p); }};
}

// --- The centre ---

void Work::openCentre(IPlayer& player, Ticket ticket) {
    if (!atCentre(player)) return;
    if (crewOf(player.getID())) {
        showCurrent(player);
        return;
    }
    const auto me = worker(player, ticket);
    if (!me) return;
    tasks_.run(ticket, [this, me = *me] { return work_.list(me); },
        [this](IPlayer& p, Ticket, rp::work::WorkListResponse jobs) {
            if (crewOf(p.getID()) || !atCentre(p)) return;
            if (jobs.status() != STATUS_CODE_OK) {
                PlayerTasks::fail(p, jobs.message() + ".");
                return;
            }
            lobby_[p.getID()].jobs = std::move(jobs);
            showJobs(p);
        });
}

std::vector<IPlayer*> Work::candidates(IPlayer& player) {
    std::vector<IPlayer*> found;
    for (IPlayer* other : tasks_.core.getPlayers().players()) {
        if (other != &player && nextTo(player, *other, kInviteReach) && tasks_.inWorld(other->getID())) {
            found.push_back(other);
        }
    }
    return found;
}

void Work::showJobs(IPlayer& player) {
    namespace screen = rp::domain::screen;
    const auto it = lobby_.find(player.getID());
    if (it == lobby_.end()) return;
    Lobby& lobby = it->second;
    // Whoever said yes and left does not count any more.
    lobby.guests.erase(std::remove_if(lobby.guests.begin(), lobby.guests.end(),
                                      [&](Ticket g) {
                                          IPlayer* p = tasks_.core.getPlayers().get(g.playerId);
                                          return !p || !tasks_.sessions.find(g) || crewOf(g.playerId);
                                      }),
                       lobby.guests.end());
    const rp::domain::Rect w = screen::kWork;
    panels_.show(player, [&](Panels::Canvas& canvas) {
        canvas.window(w, "CENTRAL DE TRABAJO", [this](IPlayer& p, Ticket) { panels_.close(p); });
        for (int i = 0; i < lobby.jobs.offers_size() && i < static_cast<int>(screen::kWorkJobs); ++i) {
            const auto& o = lobby.jobs.offers(i);
            const Click choose = [this, kind = o.kind()](IPlayer& p, Ticket t) {
                panels_.close(p);
                start(p, t, kind);
            };
            if (!canvas.graphic()) {
                canvas.row(rp::domain::offerRow(o.name(), o.detail(), o.pay()), choose);
                continue;
            }
            const rp::domain::Rect c = screen::workCard(static_cast<std::size_t>(i));
            canvas.box(c, theme::kCard, choose);
            canvas.box({c.x, c.y, 2.0f, c.h}, theme::kGold);
            canvas.text({c.x + 8.0f, c.y + 4.0f}, theme::fit(o.name(), 22), 1.0f, theme::kText);
            canvas.text({c.x + 8.0f, c.y + 20.0f},
                        theme::fit(o.detail() + " - " + rp::domain::distanceText(o.metres()), 46), 0.8f, theme::kMuted);
            canvas.text({c.x + c.w - 8.0f, c.y + 4.0f}, "EMPEZAR", 0.85f, theme::kMuted, TextDrawAlignment_Right);
            canvas.text({c.x + c.w - 8.0f, c.y + 18.0f}, "$" + std::to_string(o.pay()), 1.0f, theme::kGold,
                        TextDrawAlignment_Right);
        }

        const auto near = candidates(player);
        const float y = w.y + screen::kWorkCrewTop;
        const std::string extra = "+" + std::to_string(lobby.jobs.crew_percent()) + " % cada uno";
        canvas.text({w.x + 8.0f, y}, near.empty() ? "En equipo: " + extra + ". No hay nadie cerca." : "Invita a tu equipo: " + extra,
                    0.8f, theme::kMuted);
        std::size_t slot = 0;
        for (IPlayer* other : near) {
            if (slot == screen::kWorkGuests) break;
            const auto guest = tasks_.inWorld(other->getID());
            if (!guest) continue;
            const bool coming = std::any_of(lobby.guests.begin(), lobby.guests.end(),
                                            [&](Ticket g) { return g == *guest; });
            const std::string name = theme::fit(nameOf(*other), 14);
            canvas.button(screen::workGuest(slot++), coming ? name + ": listo" : "Invitar: " + name,
                          theme::kCard, coming ? theme::kGood : theme::kGold, [this, guest = *guest, coming](IPlayer& p, Ticket) {
                              if (!coming) invite(p, guest);
                          });
        }
    });
    lobby.serial = panels_.serialOf(player);
}

void Work::repaint(int leader) {
    IPlayer* player = tasks_.core.getPlayers().get(leader);
    const auto it = lobby_.find(leader);
    if (!player || it == lobby_.end() || !it->second.serial) return;
    if (panels_.serialOf(*player) == it->second.serial) showJobs(*player);
}

void Work::invite(IPlayer& player, Ticket guest) {
    IPlayer* other = tasks_.core.getPlayers().get(guest.playerId);
    const auto lobby = lobby_.find(player.getID());
    if (lobby == lobby_.end()) return;
    if (!other || !tasks_.sessions.find(guest) || !nextTo(player, *other, kInviteReach)) {
        PlayerTasks::fail(player, "Ya no está cerca.");
        repaint(player.getID());
        return;
    }
    if (lobby->second.guests.size() + 1 >= kCrewMax) {
        PlayerTasks::fail(player, "El equipo está completo.");
        return;
    }
    if (crewOf(guest.playerId)) {
        PlayerTasks::fail(player, nameOf(*other) + " ya tiene un trabajo.");
        return;
    }
    if (dialogs_.isOpen(*other)) {
        PlayerTasks::fail(player, nameOf(*other) + " está con otra cosa. Prueba en un momento.");
        return;
    }
    PlayerTasks::say(player, "Invitaste a " + nameOf(*other) + ". Espera su respuesta.");
    const auto leader = tasks_.inWorld(player.getID());
    if (!leader) return;
    dialogs_.confirm(*other, "Equipo de trabajo", nameOf(player) + " te invita a trabajar en equipo. ¿Vas?",
                     [this, leader = *leader, guest](IPlayer& p, Ticket, const DialogReply&) {
                         IPlayer* boss = tasks_.core.getPlayers().get(leader.playerId);
                         const auto it = lobby_.find(leader.playerId);
                         if (!boss || !tasks_.sessions.find(leader) || it == lobby_.end() || crewOf(leader.playerId) ||
                             it->second.guests.size() + 1 >= kCrewMax || crewOf(p.getID())) {
                             PlayerTasks::fail(p, "Ese equipo ya salió o está completo.");
                             return;
                         }
                         auto& guests = it->second.guests;
                         if (std::none_of(guests.begin(), guests.end(), [&](Ticket g) { return g == guest; })) guests.push_back(guest);
                         PlayerTasks::say(p, "Vas con " + nameOf(*boss) + ". Quédate cerca hasta que empiece.");
                         PlayerTasks::say(*boss, nameOf(p) + " va contigo.");
                         repaint(leader.playerId);
                     });
}

void Work::showCurrent(IPlayer& player) {
    Crew* crew = crewOf(player.getID());
    if (!crew) return;
    const rp::domain::Rect w = rp::domain::screen::kWork;
    const auto& run = crew->run;
    panels_.show(player, [&](Panels::Canvas& canvas) {
        canvas.window(w, "CENTRAL DE TRABAJO", [this](IPlayer& p, Ticket) { panels_.close(p); });
        canvas.heading({w.x + 10.0f, w.y + 32.0f}, "En ruta: " + run.name(), 1.0f, theme::kText);
        canvas.text({w.x + 10.0f, w.y + 50.0f},
                    theme::fit((run.returning() ? "" : "Parada ") + whereTo(run), 50), 0.9f, theme::kMuted);
        canvas.button({w.x + 10.0f, w.y + 76.0f, 142.0f, 26.0f}, "MARCAR", theme::kGold, theme::kPanel,
                      [this](IPlayer& p, Ticket) {
                          panels_.close(p);
                          mark(p);
                      });
        canvas.button({w.x + w.w - 152.0f, w.y + 76.0f, 142.0f, 26.0f}, "DEJAR", theme::kCard, theme::kText,
                      [this](IPlayer& p, Ticket) {
                          panels_.close(p);
                          askToLeave(p);
                      });
        canvas.text({w.x + 10.0f, w.y + 114.0f}, "Cobras al volver a la central con el vehículo.", 0.8f, theme::kMuted);
    });
}

// --- Getting into a route and out of it ---

void Work::start(IPlayer& player, Ticket ticket, const std::string& kind) {
    if (!atCentre(player)) {
        PlayerTasks::fail(player, "Tienes que estar en la central de trabajo.");
        return;
    }
    const auto me = worker(player, ticket);
    if (!me) return;
    tasks_.run(ticket, [this, me = *me, kind] { return work_.start(me, kind); },
        [this](IPlayer& p, Ticket t, rp::work::RunResponse answer) {
            if (answer.status() != STATUS_CODE_OK) {
                PlayerTasks::fail(p, answer.message() + ".");
                return;
            }
            const auto& run = answer.run();
            std::vector<Ticket> guests;
            if (const auto it = lobby_.find(p.getID()); it != lobby_.end()) guests = std::move(it->second.guests);
            lobby_.erase(p.getID());
            // Two answers in the wrong order: the newer route is the one the backend kept.
            if (const Crew* mine = crewOf(p.getID()); mine && mine->run.id() > run.id()) return;
            enter(p, t, run);
            Crew* crew = crewOf(p.getID());
            if (!crew) return;
            lend(*crew);
            if (!vehicleOf(*crew)) {
                cancel(run.id(), "No hay vehículos libres ahora. Prueba en un momento.");
                return;
            }
            seat(*crew, p);
            PlayerTasks::say(p, run.name() + ": " + std::to_string(run.stops() - 1) +
                                    (run.stops() == 2 ? " parada" : " paradas") + " y de vuelta. Cobras $" +
                                    std::to_string(run.pay()) + " al entregar el vehículo.");
            for (const Ticket guest : guests) {
                IPlayer* other = tasks_.core.getPlayers().get(guest.playerId);
                if (!other || !tasks_.sessions.find(guest) || crewOf(guest.playerId)) continue;
                if (!nextTo(p, *other, kCompanyReach)) {
                    PlayerTasks::say(p, nameOf(*other) + " se quedó lejos y no va contigo.");
                    continue;
                }
                join(*other, guest, run.id());
            }
        });
}

void Work::join(IPlayer& player, Ticket ticket, int run) {
    const auto me = worker(player, ticket);
    if (!me) return;
    tasks_.run(ticket, [this, me = *me, run] { return work_.join(me, run); },
        [this](IPlayer& p, Ticket t, rp::work::RunResponse answer) {
            if (answer.status() != STATUS_CODE_OK) {
                PlayerTasks::fail(p, answer.message() + ".");
                return;
            }
            if (!crews_.count(answer.run().id())) {  // it ended while this one was getting in
                PlayerTasks::fail(p, "Ese equipo ya no está.");
                if (const auto me = worker(p, t)) {
                    tasks_.run(t, [this, me = *me, id = answer.run().id()] { return work_.leave(me, id); },
                               [](IPlayer&, Ticket, rp::work::RunResponse) {});
                }
                return;
            }
            enter(p, t, answer.run());
            if (Crew* crew = crewOf(p.getID())) seat(*crew, p);
            PlayerTasks::say(p, "Vas en el equipo. Cobras por cada parada en la que estés.");
        });
}

void Work::enter(IPlayer& player, Ticket ticket, const rp::work::Run& run) {
    const auto* session = tasks_.sessions.find(ticket);
    if (!session) return;
    remove(player.getID());
    Crew& crew = crews_[run.id()];
    if (crew.members.empty() || run.stop() > crew.run.stop()) crew.run = run;
    crew.members.push_back({player.getID(), session->characterId()});
    runOf_[player.getID()] = run.id();
    mark(player);
    notify(player);
}

void Work::mark(IPlayer& player) {
    const Crew* crew = crewOf(player.getID());
    if (!crew) {
        PlayerTasks::fail(player, "No tienes ningún trabajo en curso.");
        return;
    }
    const auto& run = crew->run;
    for (Member& m : crews_[run.id()].members) {
        if (m.player == player.getID()) m.reached = false;
    }
    gps_.guideTo(player, {whereTo(run), vectorOf(run.position())},
                 [this](IPlayer& p) {
                     Crew* mine = crewOf(p.getID());
                     if (!mine) return;
                     for (Member& m : mine->members) {
                         if (m.player == p.getID()) m.reached = true;
                     }
                     hud_.notice(p, std::string(wordsOf(mine->run).hint), kHint);
                 });
}

void Work::askToLeave(IPlayer& player) {
    if (!crewOf(player.getID())) return;
    if (panels_.isOpen(player)) panels_.close(player);
    dialogs_.confirm(player, "Dejar el trabajo", "Si lo dejas ahora no cobras esta ruta. ¿Lo dejas?",
                     [this](IPlayer& p, Ticket t, const DialogReply&) { leave(p, t); });
}

void Work::leave(IPlayer& player, Ticket ticket) {
    const auto me = worker(player, ticket);
    const Crew* crew = crewOf(player.getID());
    if (!me || !crew) return;
    tasks_.run(ticket, [this, me = *me, run = crew->run.id()] { return work_.leave(me, run); },
        [this, run = crew->run.id()](IPlayer& p, Ticket, rp::work::RunResponse answer) {
            const Crew* mine = crewOf(p.getID());
            if (!mine || mine->run.id() != run) return;  // it ended by itself meanwhile
            if (answer.status() != STATUS_CODE_OK) {
                PlayerTasks::fail(p, answer.message() + ".");
                return;
            }
            remove(p.getID());
            PlayerTasks::say(p, "Dejaste el trabajo.");
            notify(p);
        });
}

void Work::remove(int playerId) {
    const auto it = runOf_.find(playerId);
    if (it == runOf_.end()) return;
    const int run = it->second;
    runOf_.erase(it);
    if (IPlayer* player = tasks_.core.getPlayers().get(playerId)) gps_.clear(*player);
    const auto crew = crews_.find(run);
    if (crew == crews_.end()) return;
    auto& members = crew->second.members;
    members.erase(std::remove_if(members.begin(), members.end(), [&](const Member& m) { return m.player == playerId; }),
                  members.end());
    if (!members.empty()) return;
    retire(crew->second.vehicle);
    crews_.erase(crew);
}

void Work::cancel(int runId, const std::string& why) {
    const auto it = crews_.find(runId);
    if (it == crews_.end()) return;
    const auto members = it->second.members;
    for (const Member& m : members) {
        remove(m.player);
        IPlayer* player = tasks_.core.getPlayers().get(m.player);
        const auto ticket = tasks_.inWorld(m.player);
        if (!player || !ticket) continue;
        PlayerTasks::fail(*player, why);
        hud_.notice(*player, "Trabajo cancelado");
        // Whoever listens asks the backend, so it has to know first.
        if (const auto me = worker(*player, *ticket)) {
            tasks_.run(*ticket, [this, me = *me, runId] { return work_.leave(me, runId); },
                       [this](IPlayer& p, Ticket, rp::work::RunResponse) { notify(p); });
        }
    }
}

void Work::notify(IPlayer& player) {
    if (changed_) changed_(player);
}

// --- Stops ---

void Work::onTick(TimePoint now) {
    if (now - lastLook_ < kLook) return;
    lastLook_ = now;
    std::vector<int> runs;  // looking at one may end it
    for (const auto& [id, crew] : crews_) runs.push_back(id);
    for (const int id : runs) look(id, now);
    sweep(now);
}

IPlayer* Work::doerOf(const Crew& crew) {
    const Vector3 stop = vectorOf(crew.run.position());
    IVehicle* vehicle = vehicleOf(crew);
    if (!vehicle) return nullptr;
    const auto can = [&](int id) -> IPlayer* {
        IPlayer* p = tasks_.core.getPlayers().get(id);
        if (!p || !outdoors(*p)) return nullptr;
        if (crew.run.on_foot()) {
            const bool there = p->getState() == PlayerState_OnFoot && flat(p->getPosition(), stop) <= kFootReach &&
                               flat(vehicle->getPosition(), stop) <= kCompanyReach;
            return there ? p : nullptr;
        }
        if (vehicle->getDriver() != p || flat(vehicle->getPosition(), stop) > kVehicleReach) return nullptr;
        const Vector3 v = vehicle->getVelocity();
        return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z) < kStill ? p : nullptr;
    };
    // Whoever began it goes on, even if someone else gets there too.
    if (const bool same = std::any_of(crew.members.begin(), crew.members.end(),
                                      [&](const Member& m) { return m.player == crew.doer; })) {
        if (IPlayer* p = same ? can(crew.doer) : nullptr) return p;
    }
    for (const Member& m : crew.members) {
        if (IPlayer* p = can(m.player)) return p;
    }
    return nullptr;
}

bool Work::attended(const Crew& crew, IVehicle& vehicle) {
    const Vector3 at = vehicle.getPosition();
    return std::any_of(crew.members.begin(), crew.members.end(), [&](const Member& m) {
        IPlayer* p = tasks_.core.getPlayers().get(m.player);
        return p && outdoors(*p) && flat(p->getPosition(), at) <= kCompanyReach;
    });
}

bool Work::keep(Crew& crew, TimePoint now) {
    using rp::domain::WorkPhase;
    IVehicle* vehicle = vehicleOf(crew);
    const bool whole = vehicle && !vehicle->isDead();
    const WorkPhase before = crew.watch.phase();
    const WorkPhase phase = crew.watch.look(
        {whole, whole && attended(crew, *vehicle), crew.run.stop(), crew.run.returning()}, millis(now));
    if (phase == WorkPhase::Cancelled) {
        cancel(crew.run.id(), rp::domain::endText(crew.watch.why()));  // `crew` is gone from here on
        return false;
    }
    if (phase != WorkPhase::Abandoned) {
        if (before == WorkPhase::Abandoned) {
            for (std::size_t i = 0; i < crew.members.size(); ++i) {
                IPlayer* p = tasks_.core.getPlayers().get(crew.members[i].player);
                if (!p) continue;
                hud_.notice(*p, "Sigues en ruta");
                mark(*p);
            }
        }
        return true;
    }
    crew.hold.reset();
    crew.doer = -1;
    const int left = crew.watch.secondsLeft(millis(now));
    if (before == WorkPhase::Abandoned && left == crew.countdown) return false;
    crew.countdown = left;
    const std::string clock = rp::domain::countdownText(left);
    for (const Member& m : crew.members) {
        IPlayer* p = tasks_.core.getPlayers().get(m.player);
        if (!p) continue;
        hud_.notice(*p, "Vuelve o pierdes el trabajo: " + clock);
        if (before == WorkPhase::Abandoned) continue;
        PlayerTasks::fail(*p, "Te alejaste del vehículo del trabajo. Vuelve antes de " + clock + " o se cancela.");
        gps_.guideTo(*p, {"Tu vehículo", vehicle->getPosition()});
    }
    return false;
}

void Work::look(int runId, TimePoint now) {
    const auto it = crews_.find(runId);
    if (it == crews_.end()) return;
    Crew& crew = it->second;
    if (IVehicle* vehicle = vehicleOf(crew); vehicle && now >= crew.thrownUntil) {
        IPlayer* driver = vehicle->getDriver();
        if (driver && crewOf(driver->getID()) != &crew) {
            crew.thrownUntil = now + kThrow;
            driver->removeFromVehicle(true);
            PlayerTasks::fail(*driver, "Solo puede conducirlo quien hace el trabajo.");
        }
    }
    // Engines are started by hand on this server, but not the one of a lent vehicle.
    if (IVehicle* vehicle = vehicleOf(crew); vehicle && vehicle->getParams().engine != 1) {
        VehicleParams params = vehicle->getParams();
        params.engine = 1;
        vehicle->setParams(params);
    }
    if (now < crew.busyUntil) return;  // it may be getting paid right now
    if (!keep(crew, now)) return;

    IPlayer* doer = doerOf(crew);
    if (doer && doer->getID() != crew.doer) {
        crew.hold.reset();
        crew.doer = doer->getID();
    }
    switch (crew.hold.look(doer != nullptr, millis(now), crew.run.hold_ms())) {
        case rp::domain::Hold::Step::Idle:
            if (IPlayer* p = crew.doer < 0 ? nullptr : tasks_.core.getPlayers().get(crew.doer)) {
                hud_.notice(*p, "Interrumpido: vuelve a la parada", kNext);
            }
            crew.doer = -1;
            remind(crew, now);
            break;
        case rp::domain::Hold::Step::Started:
            crew.doing = -1;
            showDoing(crew, *doer, now);
            if (crew.run.on_foot()) {
                doer->applyAnimation(AnimationData(4.1f, false, false, false, false, 0, "BOMBER", "BOM_Plant"),
                                     PlayerAnimationSyncType_Sync);
            }
            break;
        case rp::domain::Hold::Step::Going:
            showDoing(crew, *doer, now);
            break;
        case rp::domain::Hold::Step::Done:
            arrive(crew, *doer, now);
            break;
    }
}

void Work::showDoing(Crew& crew, IPlayer& doer, TimePoint now) {
    const int left = crew.hold.secondsLeft(millis(now), crew.run.hold_ms());
    if (left == crew.doing) return;
    crew.doing = left;
    // It outlives the last second: the answer that replaces it takes a moment.
    hud_.notice(doer, std::string(wordsOf(crew.run).doing) + " " + std::to_string(left) + " s");
}

void Work::remind(Crew& crew, TimePoint now) {
    const Vector3 stop = vectorOf(crew.run.position());
    for (Member& m : crew.members) {
        IPlayer* p = tasks_.core.getPlayers().get(m.player);
        if (!p || !outdoors(*p)) continue;
        const float away = flat(p->getPosition(), stop);
        if (m.reached && away > kLostReach) {  // went by without doing it
            if (!gps_.marked(*p)) mark(*p);
            m.reached = false;
            continue;
        }
        if (now < crew.quietUntil || away > kFootReach || p->getState() != PlayerState_OnFoot) continue;
        crew.quietUntil = now + kReminder;
        if (crew.run.on_foot()) {
            PlayerTasks::fail(*p, "Trae el vehículo del trabajo más cerca.");
        } else {
            PlayerTasks::fail(*p, "Esta parada se hace con el vehículo del trabajo.");
        }
    }
}

void Work::arrive(Crew& crew, IPlayer& doer, TimePoint now) {
    const auto ticket = tasks_.inWorld(doer.getID());
    if (!ticket) return;
    const auto me = worker(doer, *ticket);
    if (!me) return;
    crew.busyUntil = now + kAnswer;
    crew.hold.reset();
    std::vector<std::string> present;
    for (const Member& m : crew.members) {
        IPlayer* p = tasks_.core.getPlayers().get(m.player);
        if (p && outdoors(*p) && flat(p->getPosition(), vectorOf(crew.run.position())) <= kCompanyReach) {
            present.push_back(m.character);
        }
    }
    const int run = crew.run.id();
    tasks_.run(*ticket,
        [this, me = *me, run, stop = crew.run.stop(), present] { return work_.arrive(me, run, stop, present); },
        [this, run](IPlayer& p, Ticket, rp::work::ArriveResponse answer) { settle(run, answer, &p); },
        [this, run](rp::work::ArriveResponse answer) { settle(run, answer, nullptr); },  // the others still have to know
        [this, run](IPlayer&) {
            if (const auto it = crews_.find(run); it != crews_.end()) it->second.busyUntil = Time::now() + kRetry;
        });
}

void Work::settle(int runId, const rp::work::ArriveResponse& answer, IPlayer* doer) {
    const auto it = crews_.find(runId);
    if (it == crews_.end()) return;
    Crew& crew = it->second;
    crew.busyUntil = Time::now();
    if (answer.status() != STATUS_CODE_OK) {
        crew.busyUntil += kRetry;
        if (doer && answer.status() != STATUS_CODE_NOT_FOUND) PlayerTasks::fail(*doer, answer.message() + ".");
        if (answer.status() == STATUS_CODE_NOT_FOUND) {  // it is over there: here too
            cancel(runId, answer.message() + ".");
        } else if (doer && answer.status() == STATUS_CODE_ALREADY_EXISTS) {  // an answer got lost: ask where it goes now
            if (const auto ticket = tasks_.inWorld(doer->getID())) {
                if (const auto me = worker(*doer, *ticket)) {
                    tasks_.run(*ticket, [this, me = *me] { return work_.current(me); },
                        [this, runId](IPlayer&, Ticket, rp::work::RunResponse now) {
                            const auto found = crews_.find(runId);
                            if (found == crews_.end() || now.status() != STATUS_CODE_OK || now.run().id() != runId) return;
                            found->second.run = now.run();
                            for (const Member& m : found->second.members) {
                                if (IPlayer* p = tasks_.core.getPlayers().get(m.player)) mark(*p);
                            }
                        });
                }
            }
        }
        return;
    }
    if (doer) {
        chat_.act(*doer, std::string(wordsOf(crew.run).act));
    }
    if (answer.finished()) {
        finish(crew, answer);
        return;
    }
    crew.run = answer.run();
    crew.doer = -1;
    const std::string next = crew.run.returning() ? whereTo(crew.run) : "Siguiente: " + whereTo(crew.run);
    for (std::size_t i = 0; i < crew.members.size(); ++i) {
        IPlayer* p = tasks_.core.getPlayers().get(crew.members[i].player);
        if (!p) continue;
        hud_.notice(*p, next, kNext);
        mark(*p);
    }
}

void Work::finish(Crew& crew, const rp::work::ArriveResponse& answer) {
    const std::string name = crew.run.name();
    const auto members = crew.members;
    for (const Member& m : members) {
        remove(m.player);  // with the last one, `crew` is gone
        IPlayer* p = tasks_.core.getPlayers().get(m.player);
        if (!p) continue;
        for (const auto& payment : answer.payments()) {
            if (payment.character_id() != m.character) continue;
            showCash(*p, payment.cash());
            hud_.notice(*p, name + " terminado: +$" + std::to_string(payment.paid()));
            PlayerTasks::say(*p, "Ruta terminada: ganaste $" + std::to_string(payment.paid()) +
                                     ". Pulsa F en la central para otra.");
            announce(*p, payment.progress());
        }
        notify(*p);
    }
}

// --- The lent vehicles ---

IVehicle* Work::vehicleOf(const Crew& crew) {
    return vehicles_ && crew.vehicle >= 0 ? vehicles_->get(crew.vehicle) : nullptr;
}

void Work::lend(Crew& crew) {
    if (!vehicles_) return;
    Vector3 at = kParking;
    for (int i = 0; i < kParkingSpots; ++i) {  // the first free place of the row
        const Vector3 spot{kParking.x - static_cast<float>(i) * kParkingGap, kParking.y, kParking.z};
        bool taken = false;
        for (IVehicle* v : *vehicles_) {
            if (flat(v->getPosition(), spot) < kParkingGap * 0.6f) taken = true;
        }
        if (taken) continue;
        at = spot;
        break;
    }
    IVehicle* vehicle = vehicles_->create(false, crew.run.vehicle(), at, kParkingAngle, 1, 1);
    if (!vehicle) return;
    crew.vehicle = vehicle->getID();
    VehicleParams params;
    params.engine = 1;
    vehicle->setParams(params);
}

void Work::seat(Crew& crew, IPlayer& player) {
    IVehicle* vehicle = vehicleOf(crew);
    if (!vehicle) return;
    if (!within(player.getPosition(), vehicle->getPosition(), kCompanyReach)) return;
    const int seat = vehicle->getDriver() || crew.members.front().player != player.getID()
                         ? static_cast<int>(vehicle->getPassengers().size()) + 1
                         : 0;
    // Trucks have one seat besides the driver's; the bus, plenty.
    if (seat > (crew.run.kind() == "bus" ? 3 : 1)) {
        PlayerTasks::say(player, "No queda asiento: sigue al equipo en tu vehículo.");
        return;
    }
    tasks_.watch(player.getID()).expectMove(Time::now());
    vehicle->putPlayer(player, seat);
}

void Work::retire(int vehicle) {
    IVehicle* v = vehicles_ && vehicle >= 0 ? vehicles_->get(vehicle) : nullptr;
    if (!v) return;
    VehicleParams params = v->getParams();
    params.engine = 0;
    v->setParams(params);
    std::vector<IPlayer*> inside(v->getPassengers().begin(), v->getPassengers().end());
    if (IPlayer* driver = v->getDriver()) inside.push_back(driver);
    for (IPlayer* p : inside) p->removeFromVehicle(true);
    const TimePoint now = Time::now();
    leftovers_.push_back({vehicle, now, now + kKeep});
}

void Work::sweep(TimePoint now) {
    leftovers_.erase(std::remove_if(leftovers_.begin(), leftovers_.end(),
                                    [&](Leftover& left) {
                                        IVehicle* v = vehicles_ ? vehicles_->get(left.vehicle) : nullptr;
                                        if (!v) return true;
                                        if (v->getDriver() || !v->getPassengers().empty()) left.emptySince = now;
                                        if (now < left.until && now - left.emptySince < kEmpty) return false;
                                        vehicles_->release(left.vehicle);
                                        return true;
                                    }),
                     leftovers_.end());
}

}  // namespace rp::features
