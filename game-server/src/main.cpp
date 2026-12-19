#include <chrono>
#include <unordered_map>

#include "core/async_dispatcher.hpp"
#include "core/player_session.hpp"

// Note: Include open.mp SDK headers when compiling against OMP_SDK_DIR:
// #include <sdk.hpp>

namespace rp {

/// Minimal component skeleton showing how open.mp lifecycle events
/// integrate with AsyncDispatcher and PlayerSession.
class RpCoreComponent /* final : public IComponent, public CoreEventHandler, public PlayerConnectEventHandler */ {
public:
    void onLoad() {
        dispatcher_ = std::make_unique<rp::core::AsyncDispatcher>(4);
    }

    void onTick(/* Microseconds elapsed, TimePoint now */) {
        if (dispatcher_) {
            dispatcher_->drain();
        }
    }

    void onPlayerConnect(int playerId) {
        sessions_.emplace(playerId, rp::core::PlayerSession{playerId});
    }

    void onPlayerDisconnect(int playerId) {
        auto it = sessions_.find(playerId);
        if (it == sessions_.end()) return;

        it->second.transitionTo(rp::core::SessionState::Disconnecting);
        // TODO: If it->second.isDirty() && !it->second.characterId().empty(),
        // dispatch final SaveCharacterState + Logout gRPC call here.
        sessions_.erase(it);
    }

    void onFree() {
        if (dispatcher_) {
            dispatcher_->stop();
        }
    }

private:
    std::unique_ptr<rp::core::AsyncDispatcher> dispatcher_;
    std::unordered_map<int, rp::core::PlayerSession> sessions_;
};

}  // namespace rp

// COMPONENT_ENTRY_POINT() { return new rp::RpCoreComponent(); }
