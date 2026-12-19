#pragma once

#include <string>

#include "domain/character.hpp"
#include "domain/money_command.hpp"
#include "economy/economy.grpc.pb.h"

namespace rp::infrastructure {

class Rpc;

/// Money. The backend owns it; these calls only ask.
class EconomyGateway {
public:
    explicit EconomyGateway(const Rpc& rpc);
    rp::economy::BalanceResponse balance(const rp::domain::Credentials& who,
                                         const std::string& characterId);
    rp::economy::DeathResponse chargeDeath(const rp::domain::Credentials& who,
                                           const std::string& characterId, const std::string& key);

    /// Pay or Grant. A refusal is a normal answer, with the reason in `message`.
    rp::economy::TransferResponse transfer(rp::domain::MoneyAction action,
                                           const rp::domain::Credentials& who,
                                           const std::string& characterId,
                                           const std::string& targetId, long long amount,
                                           const std::string& key);

private:
    const Rpc& rpc_;
    std::unique_ptr<rp::economy::EconomyService::Stub> stub_;
};

}  // namespace rp::infrastructure
