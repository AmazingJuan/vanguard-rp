#include "infrastructure/scenery_gateway.hpp"

#include "infrastructure/rpc.hpp"

namespace rp::infrastructure {

SceneryGateway::SceneryGateway(const Rpc& rpc)
    : rpc_(rpc), stub_(rp::scenery::SceneryService::NewStub(rpc.channel())) {}

rp::domain::Scenery SceneryGateway::load() {
    rp::scenery::LoadSceneryRequest request;
    rp::scenery::Scenery response;
    rpc_.call(*stub_, &rp::scenery::SceneryService::Stub::LoadScenery, request, response,
              Rpc::kStartupDeadline);
    return read(response);
}

SceneryReload SceneryGateway::reload(const rp::domain::Credentials& who, const std::string& characterId) {
    rp::scenery::ReloadSceneryRequest request;
    request.set_account_id(who.accountId);
    request.set_session_token(who.token);
    request.set_character_id(characterId);
    rp::scenery::ReloadSceneryResponse response;
    rpc_.call(*stub_, &rp::scenery::SceneryService::Stub::ReloadScenery, request, response);
    SceneryReload out{response.message(), std::nullopt,
                      {response.warnings().begin(), response.warnings().end()}};
    if (response.status() == rp::common::STATUS_CODE_OK) out.scenery = read(response.scenery());
    return out;
}

rp::domain::Scenery SceneryGateway::read(const rp::scenery::Scenery& s) {
    rp::domain::Scenery out;
    for (const auto& o : s.objects()) {
        out.objects.push_back({o.model(), point(o.position()), point(o.rotation()), o.interior(),
                               o.virtual_world(), o.stream_distance(), o.draw_distance()});
    }
    for (const auto& l : s.labels()) {
        out.labels.push_back({l.text(), l.colour(), point(l.position()), l.interior(),
                              l.virtual_world(), l.draw_distance(), l.test_los()});
    }
    for (const auto& p : s.pickups()) {
        out.pickups.push_back({p.model(), p.type(), point(p.position()), p.virtual_world()});
    }
    return out;
}

}  // namespace rp::infrastructure
