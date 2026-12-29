// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `c66e434b39c076fc2fb9491a3b3a06baf67b7a00c64e009647b3efa02fa4341d`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/EdgeInsets.hpp"
#include "haylen/platform/SafeAreaClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.SafeArea`, whose object fills the table of the contract with the functions of the class.
class SafeAreaProvider {
  public:
    virtual ~SafeAreaProvider() = default;

    SafeAreaProvider(const SafeAreaProvider&) = delete;
    SafeAreaProvider& operator=(const SafeAreaProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SafeAreaClient getClient() noexcept {
        return SafeAreaClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SafeAreaProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SafeAreaProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] SafeAreaClient getInner() const noexcept {
        return SafeAreaClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual EdgeInsets getInsets() noexcept = 0;

  protected:
    SafeAreaProvider() = default;

  private:
    HaylenObject inner{};

    static void getInsetsEntry(void* self, HaylenPlatformEdgeInsets* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SafeAreaClient::kName, "getInsets", {}}, [&]() noexcept { *result = EdgeInsets::toC(static_cast<SafeAreaProvider*>(self)->getInsets()); });
    }

    [[nodiscard]] static const HaylenPlatformSafeAreaTable& getTable() noexcept {
        static constexpr HaylenPlatformSafeAreaTable table{.getInsets = &SafeAreaProvider::getInsetsEntry};
        return table;
    }
};

} // namespace haylen::platform
