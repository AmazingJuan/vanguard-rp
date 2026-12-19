#include "infrastructure/supply_gateway.hpp"

#include "infrastructure/rpc.hpp"

namespace rp::infrastructure {

SupplyGateway::SupplyGateway(const Rpc& rpc)
    : rpc_(rpc), stub_(rp::supply::SupplyService::NewStub(rpc.channel())) {}

rp::supply::HarvestResponse SupplyGateway::harvest(const rp::domain::Credentials& who, const std::string& characterId,
                                                   Position at) {
    rp::supply::HarvestResponse response;
    rpc_.call(*stub_, &Stub::Harvest, request(who, characterId, at), response);
    return response;
}

rp::supply::FreightResponse SupplyGateway::freight(bool starting, const rp::domain::Credentials& who,
                                                   const std::string& characterId, Position at) {
    rp::supply::FreightResponse response;
    rpc_.call(*stub_, starting ? &Stub::StartFreight : &Stub::CurrentFreight,
              request(who, characterId, at), response);
    return response;
}

rp::supply::FreightPayResponse SupplyGateway::endFreight(bool finishing, const rp::domain::Credentials& who,
                                                         const std::string& characterId, Position at) {
    rp::supply::FreightPayResponse response;
    rpc_.call(*stub_, finishing ? &Stub::FinishFreight : &Stub::CancelFreight,
              request(who, characterId, at), response);
    return response;
}

rp::supply::SupplyRequest SupplyGateway::request(const rp::domain::Credentials& who,
                                                 const std::string& characterId, Position at) {
    rp::supply::SupplyRequest r;
    r.set_account_id(who.accountId);
    r.set_session_token(who.token);
    r.set_character_id(characterId);
    r.mutable_at()->set_x(at.x);
    r.mutable_at()->set_y(at.y);
    r.mutable_at()->set_z(at.z);
    return r;
}

}  // namespace rp::infrastructure
