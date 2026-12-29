// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `398597b0ce6c2e9850c052a4d6b22867d589c5ae7bce5d6b6c4f24e7ff6aa22e`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/content/StoreClient.hpp"
#include "haylen/content/StoresClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::content {

// The base of an implementation of `haylen.content.Stores`, whose object fills the table of the contract with the functions of the class.
class StoresProvider {
  public:
    virtual ~StoresProvider() = default;

    StoresProvider(const StoresProvider&) = delete;
    StoresProvider& operator=(const StoresProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] StoresClient getClient() noexcept {
        return StoresClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static StoresProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<StoresProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] StoresClient getInner() const noexcept {
        return StoresClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(StoreClient store, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle store) = 0;

  protected:
    StoresProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenObject store, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StoresClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<StoreClient>(store, StoresClient::kName, "add", "store");
            haylen::core::ContractArguments::requireOwner(owner, StoresClient::kName, "add", "owner");
            *result = static_cast<StoresProvider*>(self)->add(StoreClient(store), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle store, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StoresClient::kName, "remove", {}}, [&] { static_cast<StoresProvider*>(self)->remove(store); });
    }

    [[nodiscard]] static const HaylenContentStoresTable& getTable() noexcept {
        static constexpr HaylenContentStoresTable table{.add = &StoresProvider::addEntry, .remove = &StoresProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::content
