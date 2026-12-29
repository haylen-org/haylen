// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `cd69dc1f1f054c448eb92435dabd6fc88170919a36ab41cc70d9d8aab833315a`.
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

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static CoversProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<CoversProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] CoversClient getInner() const noexcept {
        return CoversClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual CoverClient cover() = 0;

  protected:
    CoversProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult coverEntry(void* self, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<CoversProvider*>(self)->cover().getObject(); });
    }

    [[nodiscard]] static const HaylenPlatformCoversTable& getTable() noexcept {
        static constexpr HaylenPlatformCoversTable table{.cover = &CoversProvider::coverEntry};
        return table;
    }
};

} // namespace haylen::platform
