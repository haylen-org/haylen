// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `dd5e96116439436dc542006503fc0dcc64032d3304e80c9cd98e84d97d52bd4d`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/xr/ExtensionClient.hpp"
#include "haylen/xr/ExtensionsClient.hpp"

namespace haylen::xr {

// The base of an implementation of `haylen.xr.Extensions`, whose object fills the table of the contract with the functions of the class.
class ExtensionsProvider {
  public:
    virtual ~ExtensionsProvider() = default;

    ExtensionsProvider(const ExtensionsProvider&) = delete;
    ExtensionsProvider& operator=(const ExtensionsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ExtensionsClient getClient() noexcept {
        return ExtensionsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ExtensionsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ExtensionsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] ExtensionsClient getInner() const noexcept {
        return ExtensionsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(ExtensionClient extension, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle extension) = 0;

  protected:
    ExtensionsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenObject extension, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ExtensionsClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<ExtensionClient>(extension, ExtensionsClient::kName, "add", "extension");
            haylen::core::ContractArguments::requireOwner(owner, ExtensionsClient::kName, "add", "owner");
            *result = static_cast<ExtensionsProvider*>(self)->add(ExtensionClient(extension), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle extension, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ExtensionsClient::kName, "remove", {}}, [&] { static_cast<ExtensionsProvider*>(self)->remove(extension); });
    }

    [[nodiscard]] static const HaylenXrExtensionsTable& getTable() noexcept {
        static constexpr HaylenXrExtensionsTable table{.add = &ExtensionsProvider::addEntry, .remove = &ExtensionsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::xr
