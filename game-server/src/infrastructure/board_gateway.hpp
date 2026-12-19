#pragma once

#include <string>

#include "board/board.grpc.pb.h"
#include "domain/character.hpp"
#include "infrastructure/rpc.hpp"

namespace rp::infrastructure {

/// The board: the day's missions and what is worth doing now.
class BoardGateway {
public:
    explicit BoardGateway(const Rpc& rpc)
        : rpc_(rpc), stub_(rp::board::BoardService::NewStub(rpc.channel())) {}

    rp::board::BoardResponse get(const rp::domain::Credentials& who, const std::string& characterId) {
        rp::board::BoardRequest request;
        request.set_account_id(who.accountId);
        request.set_session_token(who.token);
        request.set_character_id(characterId);
        rp::board::BoardResponse response;
        rpc_.call(*stub_, &rp::board::BoardService::Stub::Get, request, response);
        return response;
    }

private:
    const Rpc& rpc_;
    std::unique_ptr<rp::board::BoardService::Stub> stub_;
};

}  // namespace rp::infrastructure
