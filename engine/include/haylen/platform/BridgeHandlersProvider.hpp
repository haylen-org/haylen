// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `c86ea97ad61c108fc81e1646e8ea4498162d190d87be0be456f92ebbd64eae7c`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/BridgeHandlerClient.hpp"
#include "haylen/platform/BridgeHandlersClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.BridgeHandlers`, whose object fills the table of the contract with the functions of the class.
class BridgeHandlersProvider {
  public:
    virtual ~BridgeHandlersProvider() = default;

    BridgeHandlersProvider(const BridgeHandlersProvider&) = delete;
    BridgeHandlersProvider& operator=(const BridgeHandlersProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] BridgeHandlersClient getClient() noexcept {
        return BridgeHandlersClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static BridgeHandlersProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<BridgeHandlersProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] BridgeHandlersClient getInner() const noexcept {
        return BridgeHandlersClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view method, BridgeHandlerClient handler, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle handler) = 0;
    [[nodiscard]] virtual BridgeHandlerClient find(std::string_view method) noexcept = 0;

  protected:
    BridgeHandlersProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString method, HaylenObject handler, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BridgeHandlersClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<BridgeHandlerClient>(handler, BridgeHandlersClient::kName, "add", "handler");
            haylen::core::ContractArguments::requireOwner(owner, BridgeHandlersClient::kName, "add", "owner");
            *result = static_cast<BridgeHandlersProvider*>(self)->add(haylen::core::ContractValues::fromC(method), BridgeHandlerClient(handler), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle handler, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BridgeHandlersClient::kName, "remove", {}}, [&] { static_cast<BridgeHandlersProvider*>(self)->remove(handler); });
    }

    static HaylenObject findEntry(void* self, HaylenString method) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, BridgeHandlersClient::kName, "find", {}}, [&]() noexcept { return static_cast<BridgeHandlersProvider*>(self)->find(haylen::core::ContractValues::fromC(method)).getObject(); });
    }

    [[nodiscard]] static const HaylenPlatformBridgeHandlersTable& getTable() noexcept {
        static constexpr HaylenPlatformBridgeHandlersTable table{.add = &BridgeHandlersProvider::addEntry, .remove = &BridgeHandlersProvider::removeEntry, .find = &BridgeHandlersProvider::findEntry};
        return table;
    }
};

} // namespace haylen::platform
