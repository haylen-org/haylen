// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `0067b56bd5adc848ef1a9d1ded516d9f4314c999fb114758962d5a7be5b8febe`.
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

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual EdgeInsets getInsets() noexcept = 0;

  protected:
    SafeAreaProvider() = default;

  private:
    static void getInsetsEntry(void* self, HaylenPlatformEdgeInsets* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SafeAreaClient::kName, "getInsets", {}}, [&]() noexcept { *result = EdgeInsets::toC(static_cast<SafeAreaProvider*>(self)->getInsets()); });
    }

    [[nodiscard]] static const HaylenPlatformSafeAreaTable& getTable() noexcept {
        static constexpr HaylenPlatformSafeAreaTable table{.getInsets = &SafeAreaProvider::getInsetsEntry};
        return table;
    }
};

} // namespace haylen::platform
