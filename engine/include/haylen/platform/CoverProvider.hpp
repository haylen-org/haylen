// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `f9c0e3b507850a99856dd19ec0e3c276443083b104d47cb1e535a25fca6f4e08`.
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

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static CoverProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<CoverProvider*>(object.self) : nullptr;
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
