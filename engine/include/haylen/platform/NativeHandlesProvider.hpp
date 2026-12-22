// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `381590c99730d12e8ee80c8545d8fefbca4e370a1d8b532ab9143b62c0099f37`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/NativeHandlesClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.NativeHandles`, whose object fills the table of the contract with the functions of the class.
class NativeHandlesProvider {
  public:
    virtual ~NativeHandlesProvider() = default;

    NativeHandlesProvider(const NativeHandlesProvider&) = delete;
    NativeHandlesProvider& operator=(const NativeHandlesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] NativeHandlesClient getClient() noexcept {
        return NativeHandlesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static NativeHandlesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<NativeHandlesProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual NativeHandlesClient::Handles get() noexcept = 0;

  protected:
    NativeHandlesProvider() = default;

  private:
    static void getEntry(void* self, HaylenPlatformNativeHandlesHandles* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NativeHandlesClient::kName, "get", {}}, [&]() noexcept { *result = NativeHandlesClient::Handles::toC(static_cast<NativeHandlesProvider*>(self)->get()); });
    }

    [[nodiscard]] static const HaylenPlatformNativeHandlesTable& getTable() noexcept {
        static constexpr HaylenPlatformNativeHandlesTable table{.get = &NativeHandlesProvider::getEntry};
        return table;
    }
};

} // namespace haylen::platform
