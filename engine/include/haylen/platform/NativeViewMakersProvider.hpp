// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `6176c26e5a1d1c61c7010dd0d62676de7b8e28f02595971baa8205048ab3da8b`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/NativeViewMakerClient.hpp"
#include "haylen/platform/NativeViewMakersClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.NativeViewMakers`, whose object fills the table of the contract with the functions of the class.
class NativeViewMakersProvider {
  public:
    virtual ~NativeViewMakersProvider() = default;

    NativeViewMakersProvider(const NativeViewMakersProvider&) = delete;
    NativeViewMakersProvider& operator=(const NativeViewMakersProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] NativeViewMakersClient getClient() noexcept {
        return NativeViewMakersClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static NativeViewMakersProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<NativeViewMakersProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle add(std::string_view plugin, std::string_view view, NativeViewMakerClient maker, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle maker) = 0;

  protected:
    NativeViewMakersProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenString plugin, HaylenString view, HaylenObject maker, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NativeViewMakersClient::kName, "add", {}}, [&] { *result = static_cast<NativeViewMakersProvider*>(self)->add(haylen::core::ContractValues::fromC(plugin), haylen::core::ContractValues::fromC(view), NativeViewMakerClient(maker), owner); });
    }

    static HaylenResult removeEntry(void* self, HaylenHandle maker, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NativeViewMakersClient::kName, "remove", {}}, [&] { static_cast<NativeViewMakersProvider*>(self)->remove(maker); });
    }

    [[nodiscard]] static const HaylenPlatformNativeViewMakersTable& getTable() noexcept {
        static constexpr HaylenPlatformNativeViewMakersTable table{.add = &NativeViewMakersProvider::addEntry, .remove = &NativeViewMakersProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::platform
