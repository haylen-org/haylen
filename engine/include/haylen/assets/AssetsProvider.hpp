// The command "haylen engine contract" generates this file from `engine/contract/assets.json`, and the digest of the rest of the file is `831b6a0e80f644c054723f8137ac72b4c795e47f3733271c5cf1672453f8c214`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/assets/AssetsClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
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

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] AssetsClient getInner() const noexcept {
        return AssetsClient(inner);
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
    virtual void defineGroup(std::string_view group, std::span<const HaylenAssetsAssetsGroupEntry> entries) = 0;
    virtual void preloadGroup(std::string_view group, HaylenOwner owner, HaylenCallback events) = 0;
    virtual void unloadGroup(std::string_view group) = 0;
    virtual void listGroups(HaylenSink groups) = 0;
    [[nodiscard]] virtual AssetsClient::Group getGroup(std::string_view group) = 0;
    virtual void listGroupPaths(std::string_view group, HaylenSink paths) = 0;

  protected:
    AssetsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult loadEntry(void* self, HaylenString type, HaylenString path, HaylenVariant options, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AssetsClient::kName, "load", {}}, [&] { *result = static_cast<AssetsProvider*>(self)->load(haylen::core::ContractValues::fromC(type), haylen::core::ContractValues::fromC(path), haylen::core::ContractValues::fromC(options), owner); });
    }

    static HaylenResult preloadEntry(void* self, HaylenString type, HaylenString path, HaylenVariant options, HaylenOwner owner, HaylenCallback loaded, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AssetsClient::kName, "preload", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(loaded);
        }, [&](auto& handed) {
            const auto optionsValue = haylen::core::ContractValues::fromC(options);
            handed.pass();
            static_cast<AssetsProvider*>(self)->preload(haylen::core::ContractValues::fromC(type), haylen::core::ContractValues::fromC(path), optionsValue, owner, loaded);
        });
        // clang-format on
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

    static HaylenResult defineGroupEntry(void* self, HaylenString group, const HaylenAssetsAssetsGroupEntry* entries, size_t entriesCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AssetsClient::kName, "defineGroup", {}}, [&] { static_cast<AssetsProvider*>(self)->defineGroup(haylen::core::ContractValues::fromC(group), entriesCount == 0 ? std::span<const HaylenAssetsAssetsGroupEntry>() : std::span<const HaylenAssetsAssetsGroupEntry>(entries, entriesCount)); });
    }

    static HaylenResult preloadGroupEntry(void* self, HaylenString group, HaylenOwner owner, HaylenCallback events, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AssetsClient::kName, "preloadGroup", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(events);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<AssetsProvider*>(self)->preloadGroup(haylen::core::ContractValues::fromC(group), owner, events);
        });
        // clang-format on
    }

    static HaylenResult unloadGroupEntry(void* self, HaylenString group, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AssetsClient::kName, "unloadGroup", {}}, [&] { static_cast<AssetsProvider*>(self)->unloadGroup(haylen::core::ContractValues::fromC(group)); });
    }

    static HaylenResult listGroupsEntry(void* self, HaylenSink groups, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AssetsClient::kName, "listGroups", {}}, [&] { static_cast<AssetsProvider*>(self)->listGroups(groups); });
    }

    static HaylenResult getGroupEntry(void* self, HaylenString group, HaylenAssetsAssetsGroup* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AssetsClient::kName, "getGroup", {}}, [&] { *result = AssetsClient::Group::toC(static_cast<AssetsProvider*>(self)->getGroup(haylen::core::ContractValues::fromC(group))); });
    }

    static HaylenResult listGroupPathsEntry(void* self, HaylenString group, HaylenSink paths, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AssetsClient::kName, "listGroupPaths", {}}, [&] { static_cast<AssetsProvider*>(self)->listGroupPaths(haylen::core::ContractValues::fromC(group), paths); });
    }

    [[nodiscard]] static const HaylenAssetsAssetsTable& getTable() noexcept {
        static constexpr HaylenAssetsAssetsTable table{.load = &AssetsProvider::loadEntry, .preload = &AssetsProvider::preloadEntry, .decode = &AssetsProvider::decodeEntry, .release = &AssetsProvider::releaseEntry, .getValue = &AssetsProvider::getValueEntry, .defineGroup = &AssetsProvider::defineGroupEntry, .preloadGroup = &AssetsProvider::preloadGroupEntry, .unloadGroup = &AssetsProvider::unloadGroupEntry, .listGroups = &AssetsProvider::listGroupsEntry, .getGroup = &AssetsProvider::getGroupEntry, .listGroupPaths = &AssetsProvider::listGroupPathsEntry};
        return table;
    }
};

} // namespace haylen::assets
