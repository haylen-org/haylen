// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `f897ffa161aa8d0018197f1324ac7af2c522c6c6f68fa39daea27b720c43cc78`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/ReloadHandlerClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.ReloadHandler`, whose object fills the table of the contract with the functions of the class.
class ReloadHandlerProvider {
  public:
    virtual ~ReloadHandlerProvider() = default;

    ReloadHandlerProvider(const ReloadHandlerProvider&) = delete;
    ReloadHandlerProvider& operator=(const ReloadHandlerProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ReloadHandlerClient getClient() noexcept {
        return ReloadHandlerClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ReloadHandlerProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ReloadHandlerProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual ReloadHandlerClient::Result reload(std::string_view path) = 0;

  protected:
    ReloadHandlerProvider() = default;

  private:
    static HaylenResult reloadEntry(void* self, HaylenString path, HaylenPlatformReloadHandlerResult* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ReloadHandlerClient::kName, "reload", {}}, [&] { *result = ReloadHandlerClient::Result::toC(static_cast<ReloadHandlerProvider*>(self)->reload(haylen::core::ContractValues::fromC(path))); });
    }

    [[nodiscard]] static const HaylenPlatformReloadHandlerTable& getTable() noexcept {
        static constexpr HaylenPlatformReloadHandlerTable table{.reload = &ReloadHandlerProvider::reloadEntry};
        return table;
    }
};

} // namespace haylen::platform
