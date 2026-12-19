#pragma once

#include <string>

#include "board/board.grpc.pb.h"
#include "domain/character.hpp"
#include "infrastructure/rpc.hpp"

namespace rp::infrastructure {

/// The board and the neighbours: what to do now, who asks for what, the city's goal.
class BoardGateway {
public:
    explicit BoardGateway(const Rpc& rpc)
        : rpc_(rpc), stub_(rp::board::BoardService::NewStub(rpc.channel())) {}

    rp::board::BoardResponse get(const rp::domain::Credentials& who, const std::string& characterId, float x, float y,
                                 float z) {
        auto req = request(who, characterId);
        auto* at = req.mutable_at();
        at->set_x(x);
        at->set_y(y);
        at->set_z(z);
        return call(&rp::board::BoardService::Stub::Get, req);
    }

    /// Public: who is where, the same for everyone.
    rp::board::NeighboursResponse neighbours() {
        rp::board::NeighboursResponse response;
        rpc_.call(*stub_, &rp::board::BoardService::Stub::Neighbours, rp::board::BoardRequest{}, response);
        return response;
    }

    rp::board::ClaimGoalResponse claimGoal(const rp::domain::Credentials& who, const std::string& characterId) {
        rp::board::ClaimGoalResponse response;
        rpc_.call(*stub_, &rp::board::BoardService::Stub::ClaimGoal, request(who, characterId), response);
        return response;
    }

    rp::board::TalkResponse talk(const rp::domain::Credentials& who, const std::string& characterId,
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

private:
    static rp::board::BoardRequest request(const rp::domain::Credentials& who, const std::string& characterId) {
        rp::board::BoardRequest req;
        req.set_account_id(who.accountId);
        req.set_session_token(who.token);
        req.set_character_id(characterId);
        return req;
    }

    template <typename Method>
    rp::board::BoardResponse call(Method method, const rp::board::BoardRequest& req) {
        rp::board::BoardResponse response;
        rpc_.call(*stub_, method, req, response);
        return response;
    }

    const Rpc& rpc_;
    std::unique_ptr<rp::board::BoardService::Stub> stub_;
};

}  // namespace rp::infrastructure
