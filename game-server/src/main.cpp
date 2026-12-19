#include <sdk.hpp>

#include <chrono>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "core/async_dispatcher.hpp"
#include "core/session_registry.hpp"
#include "domain/save_rules.hpp"
#include "features/entry_flow.hpp"
#include "features/roleplay_chat.hpp"
#include "infrastructure/backend_client.hpp"

namespace {

std::string env(const char* name, const char* fallback) {
    const char* value = std::getenv(name);
    return value ? value : fallback;
}

/// Wires open.mp lifecycle events to the sessions and the backend.
class RpCoreComponent final : public IComponent,
                              public CoreEventHandler,
                              public PlayerConnectEventHandler {
public:
    PROVIDE_UID(0x7A4E6A5264C07E01);

    StringView componentName() const override { return "vanguard-rp"; }
    SemanticVersion componentVersion() const override { return SemanticVersion(0, 1, 0, 0); }

    void onLoad(ICore* core) override {
        core_ = core;
        backend_ = std::make_unique<rp::infrastructure::BackendClient>(
            env("BACKEND_ADDRESS", "127.0.0.1:50051"),
            env("GRPC_SHARED_SECRET", ""),
            env("SERVER_ID", "omp-1"));
        io_ = std::make_unique<rp::core::AsyncDispatcher>(4);
        io_->onError([this](const char* what) { core_->printLn("[rp] %s", what); });

        core_->getEventDispatcher().addEventHandler(this);
        core_->getPlayers().getPlayerConnectDispatcher().addEventHandler(this);
        chat_ = std::make_unique<rp::features::RoleplayChat>(*core_, sessions_);
        core_->getPlayers().getPlayerTextDispatcher().addEventHandler(chat_.get());

        // Sessions left open by a previous run of this server would block their owners.
        io_->dispatch(
            [this] {
                const std::string pong = backend_->ping();
                return std::make_pair(pong, backend_->resetSessions());
            },
            [this](std::pair<std::string, int> result) {
                core_->printLn("[rp] %s; stale sessions released: %d",
                               result.first.c_str(), result.second);
            });
    }

    void onInit(IComponentList* components) override {
        dialogs_ = components->queryComponent<IDialogsComponent>();
        entry_ = std::make_unique<rp::features::EntryFlow>(*core_, sessions_, *io_, *backend_);
        core_->getPlayers().getPlayerSpawnDispatcher().addEventHandler(entry_.get());
        if (dialogs_) dialogs_->getEventDispatcher().addEventHandler(entry_.get());
        else core_->printLn("[rp] the Dialogs component is required to log in");
    }

    /// Another component is going away: stop touching it.
    void onFree(IComponent* component) override {
        if (component == dialogs_) dialogs_ = nullptr;
    }

    void onTick(Microseconds, TimePoint now) override {
        if (now - lastHeartbeat_ >= kHeartbeatEvery) {
            lastHeartbeat_ = now;
            heartbeat();
            saveAll();
        }
        io_->drain();
    }

    void onPlayerConnect(IPlayer& player) override {
        if (entry_) entry_->begin(player);
    }

    void onPlayerDisconnect(IPlayer& player, PeerDisconnectReason) override {
        if (entry_) entry_->end(player.getID());
        if (chat_) chat_->end(player.getID());
        const auto session = sessions_.disconnect(player.getID());
        if (!session || session->accountId().empty()) return;

        // One job, so the save happens while the session is still valid.
        io_->dispatch(
            [this, who = rp::domain::Credentials{session->accountId(), session->sessionToken()},
             character = session->characterId(), state = snapshot(player, *session)] {
                if (state) backend_->saveCharacter(who, character, *state);
                backend_->logout(who.accountId, who.token);
            },
            [] {});
    }

    void free() override {
        if (core_) {
            if (chat_) core_->getPlayers().getPlayerTextDispatcher().removeEventHandler(chat_.get());
            if (entry_) core_->getPlayers().getPlayerSpawnDispatcher().removeEventHandler(entry_.get());
            if (entry_ && dialogs_) dialogs_->getEventDispatcher().removeEventHandler(entry_.get());
            core_->getPlayers().getPlayerConnectDispatcher().removeEventHandler(this);
            core_->getEventDispatcher().removeEventHandler(this);
        }
        if (io_) io_->stop();
        delete this;
    }

    void reset() override {}

private:
    static constexpr std::chrono::seconds kHeartbeatEvery{30};

    /// Nothing to save until the character is actually standing in the world.
    static std::optional<rp::domain::CharacterState> snapshot(
        IPlayer& player, const rp::core::PlayerSession& session) {
        if (session.characterId().empty()) return std::nullopt;
        const PlayerState mode = player.getState();
        const bool dead = mode == PlayerState_Wasted;
        if (!dead && mode != PlayerState_OnFoot && mode != PlayerState_Driver &&
            mode != PlayerState_Passenger && mode != PlayerState_Spawned) {
            return std::nullopt;
        }
        const Vector3 position = player.getPosition();
        return rp::domain::stateToSave(
            {player.getHealth(), player.getArmour(), position.x, position.y, position.z,
             player.getRotation().ToEuler().z, static_cast<int>(player.getInterior()),
             player.getVirtualWorld()},
            dead);
    }

    /// Periodic save: a crash loses at most this interval.
    void saveAll() {
        sessions_.forEach([this](rp::core::SessionTicket ticket, rp::core::PlayerSession& session) {
            IPlayer* player = core_->getPlayers().get(ticket.playerId);
            if (!player) return;
            const auto state = snapshot(*player, session);
            if (!state) return;
            io_->dispatch(
                [this, who = rp::domain::Credentials{session.accountId(), session.sessionToken()},
                 character = session.characterId(), state = *state] {
                    backend_->saveCharacter(who, character, state);
                },
                [] {});
        });
    }

    void heartbeat() {
        std::vector<std::pair<std::string, std::string>> active;
        std::vector<std::pair<rp::core::SessionTicket, std::string>> tickets;
        sessions_.forEach([&](rp::core::SessionTicket ticket, rp::core::PlayerSession& s) {
            if (s.accountId().empty()) return;
            active.emplace_back(s.accountId(), s.sessionToken());
            tickets.emplace_back(ticket, s.accountId());
        });
        if (active.empty()) return;

        io_->dispatch(
            [this, active = std::move(active)] { return backend_->heartbeat(active); },
            [this, tickets = std::move(tickets)](std::vector<std::string> lost) {
                for (const auto& accountId : lost) {
                    for (const auto& [ticket, owner] : tickets) {
                        if (owner != accountId || !sessions_.find(ticket)) continue;
                        if (IPlayer* player = core_->getPlayers().get(ticket.playerId)) {
                            player->kick();
                        }
                    }
                }
            });
    }

    ICore* core_ = nullptr;
    std::unique_ptr<rp::infrastructure::BackendClient> backend_;
    std::unique_ptr<rp::core::AsyncDispatcher> io_;
    rp::core::SessionRegistry sessions_;
    std::unique_ptr<rp::features::EntryFlow> entry_;
    std::unique_ptr<rp::features::RoleplayChat> chat_;
    IDialogsComponent* dialogs_ = nullptr;
    TimePoint lastHeartbeat_{};
};

}  // namespace

COMPONENT_ENTRY_POINT() {
    return new RpCoreComponent();
}
