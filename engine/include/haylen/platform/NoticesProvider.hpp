// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `93ce2934a0817807377c234699f1d6e3b6b7cb066da0cb559ae0a7a10b7a306e`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/NoticesClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.Notices`, whose object fills the table of the contract with the functions of the class.
class NoticesProvider {
  public:
    virtual ~NoticesProvider() = default;

    NoticesProvider(const NoticesProvider&) = delete;
    NoticesProvider& operator=(const NoticesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] NoticesClient getClient() noexcept {
        return NoticesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static NoticesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<NoticesProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] NoticesClient getInner() const noexcept {
        return NoticesClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void read(std::string_view file, HaylenCallback contents) = 0;

  protected:
    NoticesProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult readEntry(void* self, HaylenString file, HaylenCallback contents, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<NoticesProvider*>(self)->read(haylen::core::ContractValues::fromC(file), contents); });
    }

    [[nodiscard]] static const HaylenPlatformNoticesTable& getTable() noexcept {
        static constexpr HaylenPlatformNoticesTable table{.read = &NoticesProvider::readEntry};
        return table;
    }
};

} // namespace haylen::platform
