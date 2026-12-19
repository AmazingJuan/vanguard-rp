#include "infrastructure/economy_gateway.hpp"

#include "infrastructure/rpc.hpp"

namespace rp::infrastructure {

EconomyGateway::EconomyGateway(const Rpc& rpc)
    : rpc_(rpc), stub_(rp::economy::EconomyService::NewStub(rpc.channel())) {}

rp::economy::BalanceResponse EconomyGateway::balance(const rp::domain::Credentials& who,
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

rp::economy::DeathResponse EconomyGateway::chargeDeath(const rp::domain::Credentials& who,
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

rp::economy::TransferResponse EconomyGateway::transfer(rp::domain::MoneyAction action,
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

}  // namespace rp::infrastructure
