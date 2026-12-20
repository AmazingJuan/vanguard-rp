#pragma once

#include <algorithm>
#include <chrono>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

/// The weapons a connection really has, and the bullets left in them. The client says how many it
/// spent; it is never believed about having more, nor about a weapon it was not given.
namespace rp::domain {

struct Weapon {
    std::string key;  // "weapon:pistol:VG-000001"
    std::string name;
    int gameId = 0;
    int model = 0;
    bool isLong = false;
    int rounds = 0;
    int loads = 0;     // magazines loaded since it was made
    int magazine = 0;  // bullets each one adds
};

inline bool isWeapon(std::string_view key) { return key.substr(0, 7) == "weapon:"; }
/// Whether moving or using this item changes the weapons someone has ready.
inline bool touchesWeapons(std::string_view key) { return isWeapon(key) || key.substr(0, 4) == "mag_"; }

inline std::string serialOf(const std::string& key) { return key.substr(key.rfind(':') + 1); }

inline std::string roundsText(int rounds) {
    return rounds == 0 ? "Sin balas" : std::to_string(rounds) + (rounds == 1 ? " bala" : " balas");
}

class Arsenal {
public:
    using Time = std::chrono::steady_clock::time_point;

    /// What the client says takes a moment to catch up with what it was just given.
    static constexpr std::chrono::milliseconds kGrace{3000};
    /// A weapon the client stopped mentioning is empty only if it stays that way.
    static constexpr std::chrono::milliseconds kEmptyAfter{2000};

    enum class Seen { Same, Spent, Empty, TooMany };

    const std::vector<Weapon>& all() const { return weapons_; }

    const Weapon* byKey(std::string_view key) const {
        for (const auto& w : weapons_) if (w.key == key) return &w;
        return nullptr;
    }
    const Weapon* byGameId(int id) const {
        for (const auto& w : weapons_) if (w.gameId == id) return &w;
        return nullptr;
    }

    /// What the backend says they carry. The bullets spent since it was asked are kept; each magazine it
    /// knows of and we did not adds its own. True when the client has to be given its weapons again.
    bool sync(std::vector<Weapon> now, Time at) {
        bool changed = now.size() != weapons_.size();
        for (auto& w : now) {
            const Weapon* known = byKey(w.key);
            if (!known) {
                changed = true;
                continue;
            }
            const int loaded = w.loads - known->loads;
            if (loaded > 0) changed = true;
            w.rounds = loaded >= 0 ? known->rounds + loaded * w.magazine : known->rounds;
            w.loads = std::max(w.loads, known->loads);
        }
        gone_.erase(std::remove_if(gone_.begin(), gone_.end(), [&](const auto& g) { return g.second <= at; }), gone_.end());
        for (const auto& old : weapons_) {
            const bool stays = std::any_of(now.begin(), now.end(), [&](const Weapon& w) { return w.gameId == old.gameId; });
            if (!stays) gone_.emplace_back(old.gameId, at + kGrace);
        }
        weapons_ = std::move(now);
        return changed;
    }

    /// The client has just been given its weapons.
    void given(Time now) {
        quietUntil_ = now + kGrace;
        missing_.clear();
    }

    /// Whether they may have this weapon out; one just taken away is forgiven for a moment.
    bool allows(int gameId, Time now) const {
        if (gameId == 0 || byGameId(gameId)) return true;
        return std::any_of(gone_.begin(), gone_.end(), [&](const auto& g) { return g.first == gameId && now < g.second; });
    }

    /// The bullets the client says it has for a weapon; nothing when it does not mention it.
    Seen report(int gameId, std::optional<int> bullets, Time now) {
        auto it = std::find_if(weapons_.begin(), weapons_.end(), [&](const Weapon& w) { return w.gameId == gameId; });
        if (it == weapons_.end() || it->rounds == 0 || now < quietUntil_) return Seen::Same;
        const auto since = std::find_if(missing_.begin(), missing_.end(), [&](const auto& m) { return m.first == gameId; });
        if (bullets.value_or(0) <= 0) {
            if (since == missing_.end()) {
                missing_.emplace_back(gameId, now);
                return Seen::Same;
            }
            if (now - since->second < kEmptyAfter) return Seen::Same;
            missing_.erase(since);
            it->rounds = 0;
            unsaved_ = true;
            return Seen::Empty;
        }
        if (since != missing_.end()) missing_.erase(since);
        if (*bullets > it->rounds) return Seen::TooMany;
        if (*bullets == it->rounds) return Seen::Same;
        it->rounds = *bullets;
        unsaved_ = true;
        return Seen::Spent;
    }

    /// Whether bullets were spent since the last time this was asked.
    bool takeUnsaved() { return std::exchange(unsaved_, false); }

private:
    std::vector<Weapon> weapons_;
    std::vector<std::pair<int, Time>> gone_;     // taken away, forgiven until
    std::vector<std::pair<int, Time>> missing_;  // not mentioned, since
    Time quietUntil_{};
    bool unsaved_ = false;
};

}  // namespace rp::domain
