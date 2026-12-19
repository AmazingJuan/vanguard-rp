#pragma once

#include <string>

#include "domain/character.hpp"
#include "domain/money_command.hpp"
#include "economy/economy.grpc.pb.h"
#include "infrastructure/rpc.hpp"

namespace rp::infrastructure {

/// Money. The backend owns it; these calls only ask.
class EconomyGateway {
public:
    explicit EconomyGateway(const Rpc& rpc)
        : rpc_(rpc), stub_(rp::economy::EconomyService::NewStub(rpc.channel())) {}

    rp::economy::BalanceResponse balance(const rp::domain::Credentials& who,
                                         const std::string& characterId) {
        rp::economy::BalanceRequest request;
        request.set_account_id(who.accountId);
        request.set_session_token(who.token);
        request.set_character_id(characterId);
        rp::economy::BalanceResponse response;
        rpc_.call(*stub_, &rp::economy::EconomyService::Stub::GetBalance, request, response);
        Rpc::requireOk(response.status());
        return response;
    }

    rp::economy::DeathResponse chargeDeath(const rp::domain::Credentials& who,
                                           const std::string& characterId, const std::string& key) {
        rp::economy::DeathRequest request;
        request.set_account_id(who.accountId);
        request.set_session_token(who.token);
        request.set_character_id(characterId);
        request.set_idempotency_key(key);
        rp::economy::DeathResponse response;
        rpc_.call(*stub_, &rp::economy::EconomyService::Stub::ChargeDeath, request, response);
        Rpc::requireOk(response.status());
        return response;
    }

    /// Pay or Grant. A refusal is a normal answer, with the reason in `message`.
    rp::economy::TransferResponse transfer(rp::domain::MoneyAction action,
                                           const rp::domain::Credentials& who,
                                           const std::string& characterId,
                                           const std::string& targetId, long long amount,
                                           const std::string& key) {
        rp::economy::TransferRequest request;
        request.set_account_id(who.accountId);
        request.set_session_token(who.token);
        request.set_character_id(characterId);
        request.set_target_character_id(targetId);
        request.set_amount(amount);
        request.set_idempotency_key(key);
        rp::economy::TransferResponse response;
        const auto method = action == rp::domain::MoneyAction::Grant
                                ? &rp::economy::EconomyService::Stub::Grant
                                : &rp::economy::EconomyService::Stub::Pay;
        rpc_.call(*stub_, method, request, response);
        return response;
    }

private:
    const Rpc& rpc_;
    std::unique_ptr<rp::economy::EconomyService::Stub> stub_;
};

}  // namespace rp::infrastructure
