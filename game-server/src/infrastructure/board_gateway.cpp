#include "infrastructure/board_gateway.hpp"

#include "infrastructure/rpc.hpp"

namespace rp::infrastructure {

BoardGateway::BoardGateway(const Rpc& rpc)
    : rpc_(rpc), stub_(rp::board::BoardService::NewStub(rpc.channel())) {}

rp::board::BoardResponse BoardGateway::get(const rp::domain::Credentials& who, const std::string& characterId, float x, float y,
                                           float z) {
    auto req = request(who, characterId);
    auto* at = req.mutable_at();
    at->set_x(x);
    at->set_y(y);
    at->set_z(z);
    return call(&rp::board::BoardService::Stub::Get, req);
}

rp::board::NeighboursResponse BoardGateway::neighbours() {
    rp::board::NeighboursResponse response;
    rpc_.call(*stub_, &rp::board::BoardService::Stub::Neighbours, rp::board::BoardRequest{}, response);
    return response;
}

rp::board::ClaimGoalResponse BoardGateway::claimGoal(const rp::domain::Credentials& who, const std::string& characterId) {
    rp::board::ClaimGoalResponse response;
    rpc_.call(*stub_, &rp::board::BoardService::Stub::ClaimGoal, request(who, characterId), response);
    return response;
}

rp::board::TalkResponse BoardGateway::talk(const rp::domain::Credentials& who, const std::string& characterId,
                                           const std::string& neighbour, float x, float y, float z) {
    rp::board::TalkRequest req;
    req.set_account_id(who.accountId);
    req.set_session_token(who.token);
    req.set_character_id(characterId);
    req.set_neighbour(neighbour);
    auto* at = req.mutable_at();
    at->set_x(x);
    at->set_y(y);
    at->set_z(z);
    rp::board::TalkResponse response;
    rpc_.call(*stub_, &rp::board::BoardService::Stub::Talk, req, response);
    return response;
}

rp::board::BoardRequest BoardGateway::request(const rp::domain::Credentials& who, const std::string& characterId) {
    rp::board::BoardRequest req;
    req.set_account_id(who.accountId);
    req.set_session_token(who.token);
    req.set_character_id(characterId);
    return req;
}

}  // namespace rp::infrastructure
