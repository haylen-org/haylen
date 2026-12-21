// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `d009b0a3daec3f87d3852a3a52b359b7dca9f4fe4839739a5e8cd7595ba41a0d`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/BackgroundHoldClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.BackgroundHold`, whose object fills the table of the contract with the functions of the class.
class BackgroundHoldProvider {
  public:
    virtual ~BackgroundHoldProvider() = default;

    BackgroundHoldProvider(const BackgroundHoldProvider&) = delete;
    BackgroundHoldProvider& operator=(const BackgroundHoldProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] BackgroundHoldClient getClient() noexcept {
        return BackgroundHoldClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void release() noexcept = 0;

  protected:
    BackgroundHoldProvider() = default;

  private:
    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<BackgroundHoldProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenPlatformBackgroundHoldTable& getTable() noexcept {
        static constexpr HaylenPlatformBackgroundHoldTable table{.release = &BackgroundHoldProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::platform
