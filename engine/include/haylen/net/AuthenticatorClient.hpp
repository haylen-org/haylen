// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `25dbd7d5784679bf2d83d9bfa0069b4a8091ad865e7a52eb713f1c1a0ea5d9cb`.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNet.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::net {

// The client of the interface `haylen.net.Authenticator`, which calls the table of its provider. A way to sign the player in that a plugin adds to `Authenticators` under a name, such as the account of a store or of a cloud service. The ticket of a sign-in proves the account to the backend of the game, which then lets the player in, such as with a connect token for its servers.
class AuthenticatorClient final {
  public:
    // How a sign-in ended.
    enum class Outcome : std::uint32_t {
        SignedIn,
        Cancelled,
        Failed,
    };

    // How a sign-in ended, with the account, which stays valid while the callback runs.
    struct SignIn {
        static constexpr std::uint64_t kType = HAYLEN_NET_AUTHENTICATOR_SIGN_IN_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.Authenticator.SignIn";

        AuthenticatorClient::Outcome outcome{};
        std::string_view account{};
        std::string_view name{};
        std::span<const std::byte> ticket{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetAuthenticatorSignIn toC(const SignIn& value) noexcept {
            HaylenNetAuthenticatorSignIn result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.outcome = static_cast<std::uint32_t>(value.outcome);
            result.account = haylen::core::ContractValues::toC(value.account);
            result.name = haylen::core::ContractValues::toC(value.name);
            result.ticket = haylen::core::ContractValues::toC(value.ticket);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static SignIn fromC(const HaylenNetAuthenticatorSignIn& value) noexcept {
            SignIn result;
            result.outcome = static_cast<AuthenticatorClient::Outcome>(value.outcome);
            result.account = haylen::core::ContractValues::fromC(value.account);
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.ticket = haylen::core::ContractValues::fromC(value.ticket);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.net.Authenticator";

    AuthenticatorClient() = default;
    explicit AuthenticatorClient(HaylenObject object) noexcept : table(static_cast<const HaylenNetAuthenticatorTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->signIn == nullptr) {
            return "the function \"signIn\"";
        }
        if (table->signOut == nullptr) {
            return "the function \"signOut\"";
        }
        return {};
    }

    void signIn(const haylen::core::Variant& options, HaylenCallback done) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(done);
        });
        // clang-format on
        const auto optionsValue = haylen::core::ContractValues::toC(options);
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->signIn(self, optionsValue, done, failure.getError());
        failure.check(code, kName, "signIn");
    }

    void signOut() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->signOut(self, failure.getError());
        failure.check(code, kName, "signOut");
    }

  private:
    const HaylenNetAuthenticatorTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::AuthenticatorClient::Outcome> : EnumTable<haylen::net::AuthenticatorClient::Outcome> {
    static constexpr std::array<Entry, 3> kNames{{{"signedIn", Value::SignedIn}, {"cancelled", Value::Cancelled}, {"failed", Value::Failed}}};
};

} // namespace haylen::core
