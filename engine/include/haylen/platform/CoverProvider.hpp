// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `d6829f5d53208d42b418e6a7c1a1a62a77590c9f2facb39de54fc122cf180575`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/CoverClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.Cover`, whose object fills the table of the contract with the functions of the class.
class CoverProvider {
  public:
    virtual ~CoverProvider() = default;

    CoverProvider(const CoverProvider&) = delete;
    CoverProvider& operator=(const CoverProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] CoverClient getClient() noexcept {
        return CoverClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void release() noexcept = 0;

  protected:
    CoverProvider() = default;

  private:
    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<CoverProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenPlatformCoverTable& getTable() noexcept {
        static constexpr HaylenPlatformCoverTable table{.release = &CoverProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::platform
