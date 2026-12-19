#include <sdk.hpp>

#include <chrono>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "core/async_dispatcher.hpp"
#include "core/session_registry.hpp"
#include "features/entry_flow.hpp"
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
        }
        io_->drain();
    }

    void onPlayerConnect(IPlayer& player) override {
        if (entry_) entry_->begin(player);
    }

    void onPlayerDisconnect(IPlayer& player, PeerDisconnectReason) override {
        if (entry_) entry_->end(player.getID());
        const auto session = sessions_.disconnect(player.getID());
        if (!session || session->accountId().empty()) return;

        // Saving the character goes here, before the logout (issue #12).
        io_->dispatch(
            [this, account = session->accountId(), token = session->sessionToken()] {
                backend_->logout(account, token);
            },
            [] {});
    }

    void free() override {
        if (core_) {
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
    IDialogsComponent* dialogs_ = nullptr;
    TimePoint lastHeartbeat_{};
};

}  // namespace

COMPONENT_ENTRY_POINT() {
    return new RpCoreComponent();
}
