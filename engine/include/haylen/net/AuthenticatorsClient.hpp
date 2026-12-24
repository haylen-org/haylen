// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `806ee1209a0a3ffd26ea9c1154c42d9af7ccb07d95a406b2c33ecfdff0590c3f`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNet.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/net/AuthenticatorClient.hpp"

namespace haylen::net {

// The client of the service `haylen.net.Authenticators`, which calls the table of its provider. The authenticators that plugins add by name, which sign the player in.
class AuthenticatorsClient final {
  public:
    static constexpr std::string_view kName = "haylen.net.Authenticators";

    AuthenticatorsClient() = default;
    explicit AuthenticatorsClient(HaylenObject object) noexcept : table(static_cast<const HaylenNetAuthenticatorsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, AuthenticatorClient authenticator, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), authenticator.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle authenticator) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, authenticator, failure.getError());
        failure.check(code, kName, "remove");
    }

    [[nodiscard]] AuthenticatorClient find(std::string_view name) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->find(self, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "find");
        failure.require(result, kName, "find");
        return AuthenticatorClient(result);
    }

  private:
    const HaylenNetAuthenticatorsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::net
