// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `23a1bf9300b15849f5107d790d6b38c2daa66c822573d0bf98b0ad67b7a1177d`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/ScreenOpenerClient.hpp"
#include "haylen/platform/ScreenOpenersClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.ScreenOpeners`, whose object fills the table of the contract with the functions of the class.
class ScreenOpenersProvider {
  public:
    virtual ~ScreenOpenersProvider() = default;

    ScreenOpenersProvider(const ScreenOpenersProvider&) = delete;
    ScreenOpenersProvider& operator=(const ScreenOpenersProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ScreenOpenersClient getClient() noexcept {
        return ScreenOpenersClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle add(std::string_view plugin, std::string_view screen, ScreenOpenerClient opener, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle opener) = 0;

  protected:
    ScreenOpenersProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenString plugin, HaylenString screen, HaylenObject opener, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScreenOpenersClient::kName, "add", {}}, [&] { *result = static_cast<ScreenOpenersProvider*>(self)->add(haylen::core::ContractValues::fromC(plugin), haylen::core::ContractValues::fromC(screen), ScreenOpenerClient(opener), owner); });
    }

    static HaylenResult removeEntry(void* self, HaylenHandle opener, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScreenOpenersClient::kName, "remove", {}}, [&] { static_cast<ScreenOpenersProvider*>(self)->remove(opener); });
    }

    [[nodiscard]] static const HaylenPlatformScreenOpenersTable& getTable() noexcept {
        static constexpr HaylenPlatformScreenOpenersTable table{.add = &ScreenOpenersProvider::addEntry, .remove = &ScreenOpenersProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::platform
