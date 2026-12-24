// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `e80c47008b09b465f3b7c8fa2cdf08596ab2439f813d20d4ec418433941d0318`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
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

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static AuthenticatorProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<AuthenticatorProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void signIn(const haylen::core::Variant& options, HaylenCallback done) = 0;
    virtual void signOut() = 0;

  protected:
    AuthenticatorProvider() = default;

  private:
    static HaylenResult signInEntry(void* self, HaylenVariant options, HaylenCallback done, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AuthenticatorClient::kName, "signIn", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(done);
        }, [&](auto& handed) {
            const auto optionsValue = haylen::core::ContractValues::fromC(options);
            handed.pass();
            static_cast<AuthenticatorProvider*>(self)->signIn(optionsValue, done);
        });
        // clang-format on
    }

    static HaylenResult signOutEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AuthenticatorClient::kName, "signOut", {}}, [&] { static_cast<AuthenticatorProvider*>(self)->signOut(); });
    }

    [[nodiscard]] static const HaylenNetAuthenticatorTable& getTable() noexcept {
        static constexpr HaylenNetAuthenticatorTable table{.signIn = &AuthenticatorProvider::signInEntry, .signOut = &AuthenticatorProvider::signOutEntry};
        return table;
    }
};

} // namespace haylen::net
