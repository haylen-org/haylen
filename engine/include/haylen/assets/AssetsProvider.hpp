// The command "haylen engine contract" generates this file from `engine/contract/assets.json`, and the digest of the rest of the file is `12fab124995d89a9a4f533bbf0eca7a53bf3514d73f1e67e680f154266a89ed7`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/assets/AssetsClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::assets {

// The base of an implementation of `haylen.assets.Assets`, whose object fills the table of the contract with the functions of the class.
class AssetsProvider {
  public:
    virtual ~AssetsProvider() = default;

    AssetsProvider(const AssetsProvider&) = delete;
    AssetsProvider& operator=(const AssetsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] AssetsClient getClient() noexcept {
        return AssetsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static AssetsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<AssetsProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle load(std::string_view type, std::string_view path, const haylen::core::Variant& options, HaylenOwner owner) = 0;
    virtual void preload(std::string_view type, std::string_view path, const haylen::core::Variant& options, HaylenOwner owner, HaylenCallback loaded) = 0;
    [[nodiscard]] virtual HaylenHandle decode(std::string_view type, std::string_view name, std::span<const std::byte> bytes, const haylen::core::Variant& options, HaylenOwner owner) = 0;
    virtual void release(HaylenHandle asset) = 0;
    [[nodiscard]] virtual HaylenInstance getValue(HaylenHandle asset) = 0;

  protected:
    AssetsProvider() = default;

  private:
    static HaylenResult loadEntry(void* self, HaylenString type, HaylenString path, HaylenVariant options, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AssetsClient::kName, "load", {}}, [&] { *result = static_cast<AssetsProvider*>(self)->load(haylen::core::ContractValues::fromC(type), haylen::core::ContractValues::fromC(path), haylen::core::ContractValues::fromC(options), owner); });
    }

    static HaylenResult preloadEntry(void* self, HaylenString type, HaylenString path, HaylenVariant options, HaylenOwner owner, HaylenCallback loaded, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AssetsClient::kName, "preload", {}}, [&] { static_cast<AssetsProvider*>(self)->preload(haylen::core::ContractValues::fromC(type), haylen::core::ContractValues::fromC(path), haylen::core::ContractValues::fromC(options), owner, loaded); });
    }

    static HaylenResult decodeEntry(void* self, HaylenString type, HaylenString name, HaylenBytes bytes, HaylenVariant options, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AssetsClient::kName, "decode", {}}, [&] { *result = static_cast<AssetsProvider*>(self)->decode(haylen::core::ContractValues::fromC(type), haylen::core::ContractValues::fromC(name), haylen::core::ContractValues::fromC(bytes), haylen::core::ContractValues::fromC(options), owner); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle asset, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AssetsClient::kName, "release", {}}, [&] { static_cast<AssetsProvider*>(self)->release(asset); });
    }

    static HaylenResult getValueEntry(void* self, HaylenHandle asset, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AssetsClient::kName, "getValue", {}}, [&] { *result = static_cast<AssetsProvider*>(self)->getValue(asset); });
    }

    [[nodiscard]] static const HaylenAssetsAssetsTable& getTable() noexcept {
        static constexpr HaylenAssetsAssetsTable table{.load = &AssetsProvider::loadEntry, .preload = &AssetsProvider::preloadEntry, .decode = &AssetsProvider::decodeEntry, .release = &AssetsProvider::releaseEntry, .getValue = &AssetsProvider::getValueEntry};
        return table;
    }
};

} // namespace haylen::assets
