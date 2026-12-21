// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `f65d5a0b6ce152bf98b1afb178bb058a7f05e501535fdbf0a1e0c71b47b5c955`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/net/AuthenticatorClient.hpp"

namespace haylen::net {

// The base of an implementation of `haylen.net.Authenticator`, whose object fills the table of the contract with the functions of the class.
class AuthenticatorProvider {
  public:
    virtual ~AuthenticatorProvider() = default;

    AuthenticatorProvider(const AuthenticatorProvider&) = delete;
    AuthenticatorProvider& operator=(const AuthenticatorProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] AuthenticatorClient getClient() noexcept {
        return AuthenticatorClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void signIn(const core::Variant& options, HaylenCallback done) = 0;
    virtual void signOut() = 0;

  protected:
    AuthenticatorProvider() = default;

  private:
    static HaylenResult signInEntry(void* self, HaylenVariant options, HaylenCallback done, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, AuthenticatorClient::kName, "signIn", {}}, [&] { static_cast<AuthenticatorProvider*>(self)->signIn(core::ContractValues::fromC(options), done); });
    }

    static HaylenResult signOutEntry(void* self, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, AuthenticatorClient::kName, "signOut", {}}, [&] { static_cast<AuthenticatorProvider*>(self)->signOut(); });
    }

    [[nodiscard]] static const HaylenNetAuthenticatorTable& getTable() noexcept {
        static constexpr HaylenNetAuthenticatorTable table{.signIn = &AuthenticatorProvider::signInEntry, .signOut = &AuthenticatorProvider::signOutEntry};
        return table;
    }
};

} // namespace haylen::net
