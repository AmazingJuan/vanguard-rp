#pragma once

#include <sdk.hpp>

#include <Server/Components/TextDraws/textdraws.hpp>

#include <chrono>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "core/session_registry.hpp"
#include "domain/key_hint.hpp"
#include "domain/layout.hpp"
#include "domain/theme.hpp"
#include "features/feature.hpp"

namespace rp::core {
class PlayerSession;
}

namespace rp::features {

class Dialogs;
class Interaction;
class PlayerTasks;

/// A small line above the notices: "F  Entrar a Casa", naming what F does here (the very option
/// the key runs, from Interaction::actionFor). Repainted only when it changes; not shown driving
/// or with a window open. The ranking runs again only when the person moved or changed state, or
/// once a second; but right after F acted, and as soon as a window closes or opens, at once.
class KeyHints final : public Feature {
public:
    KeyHints(PlayerTasks& tasks, Interaction& interaction, Dialogs& dialogs);

    /// Looks again at the next tick, whatever the last look said.
    void refresh(IPlayer& player);
    void onTick(TimePoint now) override;
    void onLeave(IPlayer& player, const rp::core::PlayerSession&) override;

private:
    static constexpr float kTop = rp::domain::screen::kHint.y;

    struct Shown {
        std::string text;
        std::vector<int> ids;
        std::optional<rp::domain::Look> looked;  // what the last ranking was made from
        TimePoint at{};
    };

    static rp::domain::Look lookOf(IPlayer& player, bool dialog);
    void update(IPlayer& player, rp::core::SessionTicket ticket);

    PlayerTasks& tasks_;
    Interaction& interaction_;
    Dialogs& dialogs_;
    std::unordered_map<int, Shown> shown_;
    std::unordered_set<int> invalid_;
    TimePoint last_{};
};

}  // namespace rp::features
