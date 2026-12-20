#pragma once

#include <string>
#include <string_view>

/// Crates: one kind of weapon, or its magazines, carried in both arms.
namespace rp::domain {

/// What the window of a crate shows. The reasons are the backend's; empty when it can be done.
struct Crate {
    bool ok = false;
    std::string message;  // why not, or what was just moved
    std::string name;
    int model = 0;  // of what is inside
    int count = 0;
    int capacity = 0;
    int carried = 0;  // how many of the same they carry
    bool weapons = false;
    std::string takeRefusal;
    std::string putRefusal;
};

inline bool isCrate(std::string_view key) { return key.substr(0, 6) == "crate:"; }

inline constexpr int kWeaponCrateModel = 1271;
inline constexpr int kAmmoCrateModel = 2358;

/// Whether what is in the hand, as the backend tells it, is a crate (backend/src/inventory/crates.rules.ts).
inline bool isCrateModel(int model) { return model == kWeaponCrateModel || model == kAmmoCrateModel; }

/// Which list of the staff's workshop something goes in: "crate:gun:m4:full", "crate:gun:m4:empty" or the rest.
enum class Made { Loose, FullCrate, EmptyCrate };
inline Made madeOf(std::string_view key) {
    if (!isCrate(key)) return Made::Loose;
    return key.substr(key.rfind(':') + 1) == "full" ? Made::FullCrate : Made::EmptyCrate;
}

}  // namespace rp::domain
