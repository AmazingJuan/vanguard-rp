#pragma once

#include <stdexcept>
#include <string>

namespace rp::domain {

/// gRPC codes that mean nobody answered, as opposed to an answer that went wrong.
inline constexpr int kDeadlineExceeded = 4;
inline constexpr int kUnavailable = 14;

constexpr bool meansBackendDown(int grpcCode) {
    return grpcCode == kDeadlineExceeded || grpcCode == kUnavailable;
}

/// A backend call that did not work.
class BackendError : public std::runtime_error {
public:
    BackendError(const std::string& what, bool down) : std::runtime_error(what), down_(down) {}
    bool down() const { return down_; }

private:
    bool down_;
};

inline bool backendDown(const std::exception& e) {
    const auto* error = dynamic_cast<const BackendError*>(&e);
    return error && error->down();
}

/// One broken screen is no reason to lose the player. Without a backend, or before the
/// character is in the world, there is nothing to go on with.
constexpr bool mustLeave(bool backendIsDown, bool inWorld) { return backendIsDown || !inWorld; }

}  // namespace rp::domain
