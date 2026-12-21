// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `a9a04ff92cf65910abba941a9750e8b17c9e91fc4247c9c279f529682d4bef49`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/CoverClient.hpp"
#include "haylen/platform/CoversClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.Covers`, whose object fills the table of the contract with the functions of the class.
class CoversProvider {
  public:
    virtual ~CoversProvider() = default;

    CoversProvider(const CoversProvider&) = delete;
    CoversProvider& operator=(const CoversProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] CoversClient getClient() noexcept {
        return CoversClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual CoverClient cover() noexcept = 0;

  protected:
    CoversProvider() = default;

  private:
    static HaylenObject coverEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<CoversProvider*>(self)->cover().getObject(); });
    }

    [[nodiscard]] static const HaylenPlatformCoversTable& getTable() noexcept {
        static constexpr HaylenPlatformCoversTable table{.cover = &CoversProvider::coverEntry};
        return table;
    }
};

} // namespace haylen::platform
