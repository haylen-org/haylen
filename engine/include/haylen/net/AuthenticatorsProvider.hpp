// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `a4fa358b54be0b6749b24febda36a1936c42750d5e268161ae7cb282738bd572`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/net/AuthenticatorClient.hpp"
#include "haylen/net/AuthenticatorsClient.hpp"

namespace haylen::net {

// The base of an implementation of `haylen.net.Authenticators`, whose object fills the table of the contract with the functions of the class.
class AuthenticatorsProvider {
  public:
    virtual ~AuthenticatorsProvider() = default;

    AuthenticatorsProvider(const AuthenticatorsProvider&) = delete;
    AuthenticatorsProvider& operator=(const AuthenticatorsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] AuthenticatorsClient getClient() noexcept {
        return AuthenticatorsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static AuthenticatorsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<AuthenticatorsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] AuthenticatorsClient getInner() const noexcept {
        return AuthenticatorsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, AuthenticatorClient authenticator, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle authenticator) = 0;
    [[nodiscard]] virtual AuthenticatorClient find(std::string_view name) = 0;

  protected:
    AuthenticatorsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject authenticator, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AuthenticatorsClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<AuthenticatorClient>(authenticator, AuthenticatorsClient::kName, "add", "authenticator");
            haylen::core::ContractArguments::requireOwner(owner, AuthenticatorsClient::kName, "add", "owner");
            *result = static_cast<AuthenticatorsProvider*>(self)->add(haylen::core::ContractValues::fromC(name), AuthenticatorClient(authenticator), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle authenticator, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AuthenticatorsClient::kName, "remove", {}}, [&] { static_cast<AuthenticatorsProvider*>(self)->remove(authenticator); });
    }

    static HaylenResult findEntry(void* self, HaylenString name, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AuthenticatorsClient::kName, "find", {}}, [&] { *result = static_cast<AuthenticatorsProvider*>(self)->find(haylen::core::ContractValues::fromC(name)).getObject(); });
    }

    [[nodiscard]] static const HaylenNetAuthenticatorsTable& getTable() noexcept {
        static constexpr HaylenNetAuthenticatorsTable table{.add = &AuthenticatorsProvider::addEntry, .remove = &AuthenticatorsProvider::removeEntry, .find = &AuthenticatorsProvider::findEntry};
        return table;
    }
};

} // namespace haylen::net
