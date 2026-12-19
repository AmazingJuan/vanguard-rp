#pragma once

#include <string>
#include <vector>

#include "domain/character.hpp"
#include "domain/item.hpp"
#include "infrastructure/rpc.hpp"
#include "inventory/inventory.grpc.pb.h"

namespace rp::infrastructure {

struct ItemResult {
    bool ok;
    std::string message;
    float heal;
    float armor;
    long long cash;
    bool groundChanged;
    std::string itemName;
    int skin = 0;  // to put on, when not zero
    std::vector<std::string> notes;  // levels gained, missions done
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
    explicit InventoryGateway(const Rpc& rpc)
        : rpc_(rpc), stub_(rp::inventory::InventoryService::NewStub(rpc.channel())) {}

    std::vector<rp::domain::Item> inventory(const rp::domain::Credentials& who,
                                            const std::string& characterId) {
        rp::inventory::InventoryRequest request;
        fill(request, who, characterId);
        rp::inventory::InventoryResponse response;
        rpc_.call(*stub_, &Stub::GetInventory, request, response);
        Rpc::requireOk(response.status());
        return items(response.items());
    }

    ItemResult use(const rp::domain::Credentials& who, const std::string& characterId,
                   const std::string& item) {
        return itemCall(&Stub::UseItem, itemRequest(who, characterId, item));
    }

    ItemResult give(const rp::domain::Credentials& who, const std::string& characterId,
                    const std::string& item, const std::string& targetId) {
        auto request = itemRequest(who, characterId, item);
        request.set_target_character_id(targetId);
        return itemCall(&Stub::GiveItem, request);
    }

    ItemResult drop(const rp::domain::Credentials& who, const std::string& characterId,
                    const std::string& item, const rp::domain::Spot& at) {
        auto request = itemRequest(who, characterId, item);
        auto* where = request.mutable_at();
        where->mutable_position()->set_x(at.x);
        where->mutable_position()->set_y(at.y);
        where->mutable_position()->set_z(at.z);
        where->set_interior(at.interior);
        where->set_virtual_world(at.virtualWorld);
        return itemCall(&Stub::DropItem, request);
    }

    ItemResult pickUp(const rp::domain::Credentials& who, const std::string& characterId, int groundId) {
        rp::inventory::PickUpRequest request;
        fill(request, who, characterId);
        request.set_ground_id(groundId);
        return itemCall(&Stub::PickUp, request);
    }

    std::vector<rp::domain::GroundItem> ground() {
        rp::inventory::ListGroundRequest request;
        rp::inventory::ListGroundResponse response;
        // Also the first call after starting, when the backend may not be up yet.
        rpc_.call(*stub_, &Stub::ListGround, request, response, Rpc::kStartupDeadline);
        std::vector<rp::domain::GroundItem> out;
        for (const auto& g : response.items()) {
            const auto& p = g.at().position();
            out.push_back({g.id(), g.name(), g.model(),
                           {p.x(), p.y(), p.z(), 0.0f, g.at().interior(), g.at().virtual_world()}});
        }
        return out;
    }

    Shop shop(const rp::domain::Credentials& who, const std::string& characterId, int doorId) {
        rp::inventory::ShopRequest request;
        fill(request, who, characterId);
        request.set_door_id(doorId);
        rp::inventory::ShopResponse response;
        rpc_.call(*stub_, &Stub::GetShop, request, response);
        if (response.status() != rp::common::STATUS_CODE_OK) return {response.message(), {}, {}};
        return {{}, items(response.for_sale()), items(response.wanted()),
                response.sells_food() ? response.food() : -1};
    }

    ItemResult trade(bool buying, const rp::domain::Credentials& who, const std::string& characterId,
                     int doorId, const std::string& item) {
        rp::inventory::TradeRequest request;
        fill(request, who, characterId);
        request.set_door_id(doorId);
        request.set_item(item);
        return itemCall(buying ? &Stub::Buy : &Stub::Sell, request);
    }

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
                                                  const std::string& item) {
        rp::inventory::ItemRequest request;
        fill(request, who, characterId);
        request.set_item(item);
        return request;
    }

    template <typename Method, typename Request>
    ItemResult itemCall(Method method, const Request& request) {
        rp::inventory::ItemResult r;
        rpc_.call(*stub_, method, request, r);
        return {r.status() == rp::common::STATUS_CODE_OK, r.message(), r.heal(), r.armor(), r.cash(),
                r.ground_changed(), r.item_name(), r.skin(),
                notesOf(r.progress())};
    }

    static std::vector<std::string> notesOf(const rp::common::Progress& progress) {
        std::vector<std::string> lines;
        for (const auto& note : progress.notes()) lines.push_back(note.title() + ": " + note.text());
        return lines;
    }

    template <typename List>
    static std::vector<rp::domain::Item> items(const List& list) {
        std::vector<rp::domain::Item> out;
        for (const auto& i : list) out.push_back({i.key(), i.name(), i.quantity(), i.usable(), i.price(), i.model()});
        return out;
    }

    const Rpc& rpc_;
    std::unique_ptr<Stub> stub_;
};

}  // namespace rp::infrastructure
