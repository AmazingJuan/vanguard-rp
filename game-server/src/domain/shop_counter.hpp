#pragma once

namespace rp::domain {

/// Where the counter is inside an interior, taken from where the Optimus Roleplay map puts its
/// shop labels (the SA interior is the same one: the 24/7 at -25,-185, the bar at 500,-67 and so on).
/// Only shops have one; the same interior id can be a gym elsewhere, which this never reads.
struct ShopCounter {
    int interior;
    float x, y, z;
    const char* title;
};

inline constexpr ShopCounter kShopCounters[] = {
    {17, -29.54f, -184.99f, 1003.55f, "Caja del 24/7"},   // 24/7 (Optimus: "24/7 - Use /comprar productos")
    {11, 499.70f, -75.50f, 998.76f, "Barra"},             // bar (Optimus: "Barra")
    {10, 375.70f, -68.09f, 1001.52f, "Caja"},             // burger joint (Optimus: "Burger Shot")
    {5, 373.91f, -119.62f, 1001.49f, "Caja"},             // pizzeria (Optimus: "Pizzeria")
};

/// The counter of a shop interior, or null where no reliable position is known (clothes, guns).
inline const ShopCounter* counterOf(int interior) {
    for (const auto& counter : kShopCounters) {
        if (counter.interior == interior) return &counter;
    }
    return nullptr;
}

}  // namespace rp::domain
