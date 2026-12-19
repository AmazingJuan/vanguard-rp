#pragma once

#include <sdk.hpp>

#include "core/player_session.hpp"

namespace rp::features {

/// One slice of the game. main.cpp only creates features and forwards events.
class Feature {
public:
    virtual ~Feature() = default;

    /// Register the SDK event handlers this feature needs, and undo it.
    virtual void attach() {}
    virtual void detach() {}

    virtual void onTick(TimePoint /*now*/) {}
    virtual void onJoin(IPlayer& /*player*/) {}
    /// Called while the session is still registered.
    virtual void onLeave(IPlayer& /*player*/, const rp::core::PlayerSession& /*session*/) {}
};

}  // namespace rp::features
