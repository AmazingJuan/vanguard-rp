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
    int rounds = 0;    // in it
    int loads = 0;     // magazines loaded since it was made
    int magazine = 0;  // bullets each one adds
    int spare = 0;     // magazines for it in the bag

    /// What the game is given: with the magazines of the bag counted in, it reloads by itself as it always does.
    int bullets() const { return rounds + spare * magazine; }

    /// Bullets shot. A magazine leaves the bag when the one before it is empty; says whether any did.
    bool spend(int shot) {
        const int before = loads;
        rounds -= shot;
        while (rounds <= 0 && spare > 0) {
            rounds += magazine;
            --spare;
            ++loads;
        }
        rounds = std::max(rounds, 0);
        return loads != before;
    }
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

    /// The same after only changing its bullets.
    static constexpr std::chrono::milliseconds kShortGrace{1000};

    /// Loaded: a magazine left the bag. Lost: the client dropped a weapon that could not be empty yet.
    enum class Seen { Same, Spent, Loaded, Empty, Lost, TooMany };

    /// What the client has to be told: nothing, only how many bullets it has, or its weapons again.
    enum class Change { None, Bullets, Weapons };

    const std::vector<Weapon>& all() const { return weapons_; }

    const Weapon* byKey(std::string_view key) const {
        for (const auto& w : weapons_) if (w.key == key) return &w;
        return nullptr;
    }
    const Weapon* byGameId(int id) const {
        for (const auto& w : weapons_) if (w.gameId == id) return &w;
        return nullptr;
    }

    /// What the backend says they carry. It may not know yet of the last shots and magazines, which are kept.
    Change sync(std::vector<Weapon> now, Time at) {
        Change change = now.size() != weapons_.size() ? Change::Weapons : Change::None;
        changed_.clear();
        for (auto& w : now) {
            const Weapon* known = byKey(w.key);
            if (!known) {
                change = Change::Weapons;
                continue;
            }
            const int ahead = known->loads - w.loads;
            if (ahead >= 0) {
                w.rounds = ahead ? known->rounds : std::min(known->rounds, w.rounds);
                w.spare = std::max(0, w.spare - ahead);
                w.loads = known->loads;
            } else {
                w.rounds = known->rounds - ahead * w.magazine;
            }
            if (w.bullets() == known->bullets()) continue;
            changed_.push_back(w.gameId);
            // An empty one is not in the client any more.
            if (known->bullets() == 0) change = Change::Weapons;
            else if (change == Change::None) change = Change::Bullets;
        }
        gone_.erase(std::remove_if(gone_.begin(), gone_.end(), [&](const auto& g) { return g.second <= at; }), gone_.end());
        for (const auto& old : weapons_) {
            const bool stays = std::any_of(now.begin(), now.end(), [&](const Weapon& w) { return w.gameId == old.gameId; });
            if (!stays) gone_.emplace_back(old.gameId, at + kGrace);
        }
        weapons_ = std::move(now);
        return change;
    }

    /// The weapons whose bullets changed in the last sync.
    const std::vector<int>& changed() const { return changed_; }

    /// The client has just been given its weapons, or their bullets.
    void given(Time now, std::chrono::milliseconds grace = kGrace) {
        quietUntil_ = now + grace;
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
        if (it == weapons_.end() || it->bullets() == 0 || now < quietUntil_) return Seen::Same;
        const auto since = std::find_if(missing_.begin(), missing_.end(), [&](const auto& m) { return m.first == gameId; });
        if (bullets.value_or(0) <= 0) {
            if (since == missing_.end()) {
                missing_.emplace_back(gameId, now);
                return Seen::Same;
            }
            if (now - since->second < kEmptyAfter) return Seen::Same;
            missing_.erase(since);
            if (it->bullets() > it->magazine) return Seen::Lost;  // nobody shoots that many unseen
            it->spend(it->bullets());
            unsaved_ = true;
            return Seen::Empty;
        }
        if (since != missing_.end()) missing_.erase(since);
        const int shot = it->bullets() - *bullets;
        if (shot < 0) return Seen::TooMany;
        if (shot == 0) return Seen::Same;
        unsaved_ = true;
        return it->spend(shot) ? Seen::Loaded : Seen::Spent;
    }

    /// Whether bullets were spent since the last time this was asked.
    bool takeUnsaved() { return std::exchange(unsaved_, false); }

private:
    std::vector<Weapon> weapons_;
    std::vector<std::pair<int, Time>> gone_;     // taken away, forgiven until
    std::vector<std::pair<int, Time>> missing_;  // not mentioned, since
    std::vector<int> changed_;
    Time quietUntil_{};
    bool unsaved_ = false;
};

}  // namespace rp::domain
