// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `69cfcfdb92ba7c1cdb72ca3356001e4791d99c19663d366d5d05962725d5d955`.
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

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void read(std::string_view file, HaylenCallback contents) = 0;

  protected:
    NoticesProvider() = default;

  private:
    static HaylenResult readEntry(void* self, HaylenString file, HaylenCallback contents, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<NoticesProvider*>(self)->read(haylen::core::ContractValues::fromC(file), contents); });
    }

    [[nodiscard]] static const HaylenPlatformNoticesTable& getTable() noexcept {
        static constexpr HaylenPlatformNoticesTable table{.read = &NoticesProvider::readEntry};
        return table;
    }
};

} // namespace haylen::platform
