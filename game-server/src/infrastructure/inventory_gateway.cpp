#include "infrastructure/inventory_gateway.hpp"

#include "infrastructure/rpc.hpp"

namespace rp::infrastructure {

namespace {

rp::domain::Crate crateFrom(const rp::inventory::CrateResponse& r) {
    return {r.status() == rp::common::STATUS_CODE_OK, r.message(), r.name(), r.model(), r.count(), r.capacity(),
            r.carried(), r.weapons(), r.take_refusal(), r.put_refusal()};
}

}  // namespace

InventoryGateway::InventoryGateway(const Rpc& rpc)
    : rpc_(rpc), stub_(rp::inventory::InventoryService::NewStub(rpc.channel())) {}

rp::domain::Bag InventoryGateway::inventory(const rp::domain::Credentials& who, const std::string& characterId) {
    rp::inventory::InventoryRequest request;
    fill(request, who, characterId);
    rp::inventory::InventoryResponse response;
    rpc_.call(*stub_, &Stub::GetInventory, request, response);
    Rpc::requireOk(response.status());
    return {items(response.items()), response.slots_used(), response.slots(), response.hand_model()};
}

ItemResult InventoryGateway::use(const rp::domain::Credentials& who, const std::string& characterId,
                                 const std::string& item, float health, float armour) {
    auto request = itemRequest(who, characterId, item);
    request.set_health(health);
    request.set_armor(armour);
    return itemCall(&Stub::UseItem, request);
}

ItemResult InventoryGateway::give(const rp::domain::Credentials& who, const std::string& characterId,
                                  const std::string& item, const std::string& targetId) {
    auto request = itemRequest(who, characterId, item);
    request.set_target_character_id(targetId);
    return itemCall(&Stub::GiveItem, request);
}

ItemResult InventoryGateway::drop(const rp::domain::Credentials& who, const std::string& characterId,
                                  const std::string& item, const rp::domain::Spot& at) {
    auto request = itemRequest(who, characterId, item);
    auto* where = request.mutable_at();
    where->mutable_position()->set_x(at.x);
    where->mutable_position()->set_y(at.y);
    where->mutable_position()->set_z(at.z);
    where->set_angle(at.angle);
    where->set_interior(at.interior);
    where->set_virtual_world(at.virtualWorld);
    return itemCall(&Stub::DropItem, request);
}

ItemResult InventoryGateway::pickUp(const rp::domain::Credentials& who, const std::string& characterId, int groundId) {
    rp::inventory::PickUpRequest request;
    fill(request, who, characterId);
    request.set_ground_id(groundId);
    return itemCall(&Stub::PickUp, request);
}

std::vector<rp::domain::GroundItem> InventoryGateway::ground() {
    rp::inventory::ListGroundRequest request;
    rp::inventory::ListGroundResponse response;
    // Also the first call after starting, when the backend may not be up yet.
    rpc_.call(*stub_, &Stub::ListGround, request, response, Rpc::kStartupDeadline);
    std::vector<rp::domain::GroundItem> out;
    for (const auto& g : response.items()) {
        const auto& p = g.at().position();
        out.push_back({g.id(), g.item(), g.name(), g.model(),
                       {p.x(), p.y(), p.z(), g.at().angle(), g.at().interior(), g.at().virtual_world()},
                       g.count(), g.capacity()});
    }
    return out;
}

rp::domain::Crate InventoryGateway::crate(const rp::domain::Credentials& who, const std::string& characterId,
                                          int groundId) {
    rp::inventory::PickUpRequest request;
    fill(request, who, characterId);
    request.set_ground_id(groundId);
    rp::inventory::CrateResponse response;
    rpc_.call(*stub_, &Stub::OpenCrate, request, response);
    return crateFrom(response);
}

rp::domain::Crate InventoryGateway::moveCrate(const rp::domain::Credentials& who, const std::string& characterId,
                                              int groundId, bool into, int quantity) {
    rp::inventory::MoveCrateRequest request;
    fill(request, who, characterId);
    request.set_ground_id(groundId);
    request.set_into(into);
    request.set_quantity(quantity);
    rp::inventory::CrateResponse response;
    rpc_.call(*stub_, &Stub::MoveCrate, request, response);
    return crateFrom(response);
}

Shop InventoryGateway::shop(const rp::domain::Credentials& who, const std::string& characterId, int doorId) {
    rp::inventory::ShopRequest request;
    fill(request, who, characterId);
    request.set_door_id(doorId);
    rp::inventory::ShopResponse response;
    rpc_.call(*stub_, &Stub::GetShop, request, response);
    if (response.status() != rp::common::STATUS_CODE_OK) return {response.message(), {}, {}};
    return {{}, items(response.for_sale()), items(response.wanted()),
            response.sells_food() ? response.food() : -1};
}

ItemResult InventoryGateway::trade(bool buying, const rp::domain::Credentials& who, const std::string& characterId,
                                   int doorId, const std::string& item) {
    rp::inventory::TradeRequest request;
    fill(request, who, characterId);
    request.set_door_id(doorId);
    request.set_item(item);
    return itemCall(buying ? &Stub::Buy : &Stub::Sell, request);
}

std::vector<rp::domain::Weapon> InventoryGateway::syncWeapons(const rp::domain::Credentials& who,
                                                              const std::string& characterId,
                                                              const std::vector<rp::domain::Weapon>& left) {
    rp::inventory::SyncWeaponsRequest request;
    fill(request, who, characterId);
    for (const auto& w : left) {
        auto* row = request.add_left();
        row->set_item(w.key);
        row->set_rounds(w.rounds);
        row->set_loads(w.loads);
    }
    rp::inventory::SyncWeaponsResponse response;
    rpc_.call(*stub_, &Stub::SyncWeapons, request, response);
    Rpc::requireOk(response.status());
    std::vector<rp::domain::Weapon> out;
    for (const auto& w : response.weapons()) {
        out.push_back({w.key(), w.name(), w.game_id(), w.model(), w.long_(), w.rounds(), w.loads(), w.magazine(), w.spare()});
    }
    return out;
}

Shop InventoryGateway::creatable(const rp::domain::Credentials& who, const std::string& characterId) {
    rp::inventory::InventoryRequest request;
    fill(request, who, characterId);
    rp::inventory::InventoryResponse response;
    rpc_.call(*stub_, &Stub::ListCreatable, request, response);
    if (response.status() != rp::common::STATUS_CODE_OK) return {response.message(), {}, {}};
    return {{}, items(response.items()), {}};
}

ItemResult InventoryGateway::create(const rp::domain::Credentials& who, const std::string& characterId,
                                    const std::string& item) {
    return itemCall(&Stub::CreateItem, itemRequest(who, characterId, item));
}

rp::inventory::ItemRequest InventoryGateway::itemRequest(const rp::domain::Credentials& who,
                                                         const std::string& characterId,
                                                         const std::string& item) {
    rp::inventory::ItemRequest request;
    fill(request, who, characterId);
    request.set_item(item);
    return request;
}

}  // namespace rp::infrastructure
