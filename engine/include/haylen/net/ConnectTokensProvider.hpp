// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `ab19131be91b5016f277073af427567648121bbd8cf8abf8b6fce24fdce4b4d7`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/net/ConnectTokensClient.hpp"
#include "haylen/net/KeyPair.hpp"

namespace haylen::net {

// The base of an implementation of `haylen.net.ConnectTokens`, whose object fills the table of the contract with the functions of the class.
class ConnectTokensProvider {
  public:
    virtual ~ConnectTokensProvider() = default;

    ConnectTokensProvider(const ConnectTokensProvider&) = delete;
    ConnectTokensProvider& operator=(const ConnectTokensProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ConnectTokensClient getClient() noexcept {
        return ConnectTokensClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ConnectTokensProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ConnectTokensProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] ConnectTokensClient getInner() const noexcept {
        return ConnectTokensClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual KeyPair makeKeys() = 0;
    [[nodiscard]] virtual std::span<const std::byte> sign(std::span<const std::byte> secretKey, const ConnectTokensClient::TokenOptions& options) = 0;
    [[nodiscard]] virtual ConnectTokensClient::Claims verify(std::span<const std::byte> token, std::span<const std::byte> publicKey) = 0;

  protected:
    ConnectTokensProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult makeKeysEntry(void* self, HaylenNetKeyPair* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ConnectTokensClient::kName, "makeKeys", {}}, [&] { *result = KeyPair::toC(static_cast<ConnectTokensProvider*>(self)->makeKeys()); });
    }

    static HaylenResult signEntry(void* self, HaylenBytes secretKey, const HaylenNetConnectTokensTokenOptions* options, HaylenBytes* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ConnectTokensClient::kName, "sign", {{options == nullptr ? nullptr : &options->header, HAYLEN_NET_CONNECT_TOKENS_TOKEN_OPTIONS_TYPE, "haylen.net.ConnectTokens.TokenOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<ConnectTokensProvider*>(self)->getKnownChains(), ConnectTokensClient::kName, "sign");
            *result = haylen::core::ContractValues::toC(static_cast<ConnectTokensProvider*>(self)->sign(haylen::core::ContractValues::fromC(secretKey), ConnectTokensClient::TokenOptions::fromC(*options)));
        });
        // clang-format on
    }

    static HaylenResult verifyEntry(void* self, HaylenBytes token, HaylenBytes publicKey, HaylenNetConnectTokensClaims* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ConnectTokensClient::kName, "verify", {}}, [&] { *result = ConnectTokensClient::Claims::toC(static_cast<ConnectTokensProvider*>(self)->verify(haylen::core::ContractValues::fromC(token), haylen::core::ContractValues::fromC(publicKey))); });
    }

    [[nodiscard]] static const HaylenNetConnectTokensTable& getTable() noexcept {
        static constexpr HaylenNetConnectTokensTable table{.makeKeys = &ConnectTokensProvider::makeKeysEntry, .sign = &ConnectTokensProvider::signEntry, .verify = &ConnectTokensProvider::verifyEntry};
        return table;
    }
};

} // namespace haylen::net
