#pragma once

#include <sdk.hpp>

#include <Server/Components/Vehicles/vehicles.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/session_registry.hpp"
#include "domain/work_text.hpp"
#include "domain/work_watch.hpp"
#include "features/feature.hpp"
#include "infrastructure/work_gateway.hpp"
#include "work/work.pb.h"

namespace rp::core {
class PlayerSession;
}

namespace rp::features {

class Dialogs;
class Gps;
class Hud;
class Interaction;
class Panels;
class PlayerTasks;
class RoleplayChat;
class Spots;

/// Jobs along a route, alone or in a crew: press F at the centre, pick one, and take the lent vehicle
/// from stop to stop and back to the centre, where it is handed over. What can go wrong on the way is
/// decided by domain/work_watch.hpp, and every way out goes through remove(). Which jobs, stops and pay is the backend's call; a new job needs nothing here
/// but its words (domain/work_text.hpp).
class Work final : public Feature {
public:
    using Ticket = rp::core::SessionTicket;

    /// The route under way, for the board.
    struct Strip {
        std::string title, stop;
        std::function<void(IPlayer&, Ticket)> mark, drop;
    };

    Work(PlayerTasks& tasks, rp::infrastructure::WorkGateway& work, IVehiclesComponent*& vehicles, Spots& spots,
         Interaction& interaction, Dialogs& dialogs, Hud& hud, Gps& gps, Panels& panels, RoleplayChat& chat);

    static Vector3 centre() { return kCentre; }

    /// Whether they are on a route right now.
    bool working(int playerId) const { return runOf_.count(playerId) != 0; }
    std::optional<Strip> strip(IPlayer& player);

    /// Told whenever someone's route starts, ends or is dropped.
    void onChange(std::function<void(IPlayer&)> listener) { changed_ = std::move(listener); }

    void attach() override;
    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override;
    void onTick(TimePoint now) override;

private:
    // Must match DEPOT in the backend, which is what really checks it.
    inline static const Vector3 kCentre{1622.0f, -2324.0f, 13.5f};
    /// Where the lent vehicles appear: along the kerb, pointing the way traffic goes. To check on a client.
    /// The first place must match HOME in the backend: routes end there.
    inline static const Vector3 kParking{1622.0f, -2313.0f, 14.5f};
    static constexpr float kParkingAngle = 270.0f, kParkingGap = 15.0f;
    static constexpr int kParkingSpots = 4;

    static constexpr std::size_t kCrewMax = 3;
    static constexpr float kInviteReach = 10.0f;
    static constexpr float kFootReach = 4.0f;      // of the container
    static constexpr float kVehicleReach = 18.0f;  // of the stop, with the vehicle: some are on the pavement
    static constexpr float kCompanyReach = 40.0f;  // who counts as being at the stop, and how near the vehicle must be
    static constexpr float kLostReach = 60.0f;     // gone without doing it: the mark comes back

    struct Member {
        int player;
        std::string character;
        bool reached = false;  // got to the mark, which goes away then
    };

    /// People on the same route, as long as one of them is connected.
    struct Crew {
        rp::work::Run run;
        std::vector<Member> members;
        int vehicle = -1;
        rp::domain::WorkWatch watch;
        rp::domain::Hold hold;
        int doer = -1;
        TimePoint busyUntil{};    // an answer is on its way, or a moment after a refusal
        TimePoint quietUntil{};   // of reminders
        TimePoint thrownUntil{};  // someone else at the wheel was just told to get out
        int countdown = -1;       // the second on screen
        int doing = -1;           // the same, of the stop being done
    };

    /// A vehicle whose route is over: it goes as soon as they are out of it.
    struct Leftover {
        int vehicle;
        TimePoint emptySince;
        TimePoint until;
    };

    bool atCentre(IPlayer& player) const;
    static bool outdoors(IPlayer& player);
    std::optional<rp::infrastructure::Worker> worker(IPlayer& player, Ticket ticket);
    Crew* crewOf(int playerId);

    /// F at the centre: the jobs, or what to do with the one already taken.
    void openCentre(IPlayer& player, Ticket ticket);
    void showJobs(IPlayer& player);
    void showCurrent(IPlayer& player);

    /// People beside someone at the centre who could come along.
    std::vector<IPlayer*> candidates(IPlayer& player);
    void invite(IPlayer& player, Ticket guest);
    /// The window of the one who invites, again, if it is still up.
    void repaint(int leader);

    void start(IPlayer& player, Ticket ticket, const std::string& kind);
    void join(IPlayer& player, Ticket ticket, int run);
    void enter(IPlayer& player, Ticket ticket, const rp::work::Run& run);
    void mark(IPlayer& player);
    void askToLeave(IPlayer& player);
    void leave(IPlayer& player, Ticket ticket);

    void look(int runId, TimePoint now);
    /// Keeps the state of the job up to date. False when there is nothing else to do with it now.
    bool keep(Crew& crew, TimePoint now);
    /// Someone of the crew is beside the vehicle or in it.
    bool attended(const Crew& crew, IVehicle& vehicle);
    /// Who is doing the stop now, if anyone.
    IPlayer* doerOf(const Crew& crew);
    void remind(Crew& crew, TimePoint now);
    /// What is being done and how long is left, on screen for as long as it takes.
    void showDoing(Crew& crew, IPlayer& doer, TimePoint now);
    void arrive(Crew& crew, IPlayer& doer, TimePoint now);
    void settle(int runId, const rp::work::ArriveResponse& answer, IPlayer* doer);
    void finish(Crew& crew, const rp::work::ArriveResponse& answer);

    /// Out of the crew here, with no mark on the radar; the last one takes the vehicle with them.
    /// The only way out of a route: paid, given up, cancelled or disconnected.
    void remove(int playerId);
    /// Everyone out, unpaid, here and in the backend.
    void cancel(int runId, const std::string& why);

    void lend(Crew& crew);
    void seat(Crew& crew, IPlayer& player);
    IVehicle* vehicleOf(const Crew& crew);
    void retire(int vehicle);
    void sweep(TimePoint now);
    void notify(IPlayer& player);

    PlayerTasks& tasks_;
    rp::infrastructure::WorkGateway& work_;
    IVehiclesComponent*& vehicles_;
    Spots& spots_;
    Interaction& interaction_;
    Dialogs& dialogs_;
    Hud& hud_;
    Gps& gps_;
    Panels& panels_;
    RoleplayChat& chat_;

    struct Lobby {
        rp::work::WorkListResponse jobs;
        std::uint64_t serial = 0;      // the window on screen
        std::vector<Ticket> guests;    // said yes
    };

    std::unordered_map<int, int> runOf_;    // player -> run
    std::unordered_map<int, Crew> crews_;   // run -> crew
    std::unordered_map<int, Lobby> lobby_;  // who is choosing at the centre
    std::vector<Leftover> leftovers_;
    std::function<void(IPlayer&)> changed_;
    TimePoint lastLook_{};
};

}  // namespace rp::features
