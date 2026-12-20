#pragma once

#include <string>
#include <vector>

#include "common/types.pb.h"
#include "domain/character.hpp"
#include "domain/crate.hpp"
#include "domain/door.hpp"
#include "domain/item.hpp"
#include "domain/weapon.hpp"
#include "inventory/inventory.grpc.pb.h"

namespace rp::infrastructure {

class Rpc;

struct ItemResult {
    bool ok;
    std::string message;
    float heal;
    float armor;
    long long cash;
    bool groundChanged;
    std::string itemName;
    int skin = 0;  // to put on, when not zero
    rp::common::Progress progress;  // levels gained, errands done
    int handModel = 0;  // what is in the hand now
};

struct Shop {
    std::string message;  // set when refused
    std::vector<rp::domain::Item> forSale;
    std::vector<rp::domain::Item> wanted;
    int food = -1;  // portions left, -1 when the shop sells none
};

/// Pockets, things on the ground and shops. The backend owns all of it.
class InventoryGateway {
public:
    explicit InventoryGateway(const Rpc& rpc);
    rp::domain::Bag inventory(const rp::domain::Credentials& who, const std::string& characterId);
    ItemResult use(const rp::domain::Credentials& who, const std::string& characterId,
                   const std::string& item, float health, float armour);
    ItemResult give(const rp::domain::Credentials& who, const std::string& characterId,
                    const std::string& item, const std::string& targetId);
    /// An empty `item` is what is in the hands.
    ItemResult drop(const rp::domain::Credentials& who, const std::string& characterId,
                    const std::string& item, const rp::domain::Spot& at);
    ItemResult pickUp(const rp::domain::Credentials& who, const std::string& characterId, int groundId);
    std::vector<rp::domain::GroundItem> ground();
    /// A crate on the ground; and taking out of it, or putting in, up to `quantity` (0 puts in everything).
    rp::domain::Crate crate(const rp::domain::Credentials& who, const std::string& characterId, int groundId);
    rp::domain::Crate moveCrate(const rp::domain::Credentials& who, const std::string& characterId, int groundId,
                                bool into, int quantity);
    Shop shop(const rp::domain::Credentials& who, const std::string& characterId, int doorId);
    ItemResult trade(bool buying, const rp::domain::Credentials& who, const std::string& characterId,
                     int doorId, const std::string& item);

    /// Writes down the bullets left and returns what they carry.
    std::vector<rp::domain::Weapon> syncWeapons(const rp::domain::Credentials& who, const std::string& characterId,
                                                const std::vector<rp::domain::Weapon>& left);
    /// What the staff can make (in `forSale`), or why not.
    Shop creatable(const rp::domain::Credentials& who, const std::string& characterId);
    ItemResult create(const rp::domain::Credentials& who, const std::string& characterId, const std::string& item);

private:
    using Stub = rp::inventory::InventoryService::Stub;

    template <typename Request>
    static void fill(Request& request, const rp::domain::Credentials& who,
                     const std::string& characterId) {
        request.set_account_id(who.accountId);
        request.set_session_token(who.token);
        request.set_character_id(characterId);
    }

    static rp::inventory::ItemRequest itemRequest(const rp::domain::Credentials& who,
                                                  const std::string& characterId,
                                                  const std::string& item);

    template <typename Method, typename Request>
    ItemResult itemCall(Method method, const Request& request) {
        rp::inventory::ItemResult r;
        rpc_.call(*stub_, method, request, r);
        return {r.status() == rp::common::STATUS_CODE_OK, r.message(), r.heal(), r.armor(), r.cash(),
                r.ground_changed(), r.item_name(), r.skin(),
                r.progress(), r.hand_model()};
    }

    template <typename List>
    static std::vector<rp::domain::Item> items(const List& list) {
        std::vector<rp::domain::Item> out;
        for (const auto& i : list) out.push_back({i.key(), i.name(), i.quantity(), i.usable(), i.price(), i.model(), 1.0f, 1, i.held()});
        return out;
    }

    const Rpc& rpc_;
    std::unique_ptr<Stub> stub_;
};

}  // namespace rp::infrastructure
