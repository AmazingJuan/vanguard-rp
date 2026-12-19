#include "features/progress.hpp"

namespace rp::features {

void showCash(IPlayer& player, long long cash) {
    player.resetMoney();
    player.giveMoney(static_cast<int>(cash));
}

}  // namespace rp::features
