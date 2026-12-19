#pragma once

#include <string>

#include "board/board.grpc.pb.h"
#include "domain/character.hpp"

namespace rp::infrastructure {

class Rpc;

/// The board and the neighbours: what to do now, who asks for what, the city's goal.
class BoardGateway {
public:
    explicit BoardGateway(const Rpc& rpc);
    rp::board::BoardResponse get(const rp::domain::Credentials& who, const std::string& characterId, float x, float y,
                                 float z);

    /// Public: who is where, the same for everyone.
    rp::board::NeighboursResponse neighbours();
    rp::board::ClaimGoalResponse claimGoal(const rp::domain::Credentials& who, const std::string& characterId);
    rp::board::TalkResponse talk(const rp::domain::Credentials& who, const std::string& characterId,
                                 const std::string& neighbour, float x, float y, float z);
private:
    static rp::board::BoardRequest request(const rp::domain::Credentials& who, const std::string& characterId);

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
