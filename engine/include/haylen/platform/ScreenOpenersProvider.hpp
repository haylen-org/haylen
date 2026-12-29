// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `566138eb0f685866d19d913bcf4133a2753093cb4aa9ab52abe719f6e99f6145`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/ScreenOpenerClient.hpp"
#include "haylen/platform/ScreenOpenersClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.ScreenOpeners`, whose object fills the table of the contract with the functions of the class.
class ScreenOpenersProvider {
  public:
    virtual ~ScreenOpenersProvider() = default;

    ScreenOpenersProvider(const ScreenOpenersProvider&) = delete;
    ScreenOpenersProvider& operator=(const ScreenOpenersProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ScreenOpenersClient getClient() noexcept {
        return ScreenOpenersClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ScreenOpenersProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ScreenOpenersProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] ScreenOpenersClient getInner() const noexcept {
        return ScreenOpenersClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view plugin, std::string_view screen, ScreenOpenerClient opener, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle opener) = 0;
    [[nodiscard]] virtual ScreenOpenerClient find(std::string_view plugin, std::string_view screen) noexcept = 0;

  protected:
    ScreenOpenersProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString plugin, HaylenString screen, HaylenObject opener, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScreenOpenersClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<ScreenOpenerClient>(opener, ScreenOpenersClient::kName, "add", "opener");
            haylen::core::ContractArguments::requireOwner(owner, ScreenOpenersClient::kName, "add", "owner");
            *result = static_cast<ScreenOpenersProvider*>(self)->add(haylen::core::ContractValues::fromC(plugin), haylen::core::ContractValues::fromC(screen), ScreenOpenerClient(opener), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle opener, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScreenOpenersClient::kName, "remove", {}}, [&] { static_cast<ScreenOpenersProvider*>(self)->remove(opener); });
    }

    static HaylenObject findEntry(void* self, HaylenString plugin, HaylenString screen) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ScreenOpenersClient::kName, "find", {}}, [&]() noexcept { return static_cast<ScreenOpenersProvider*>(self)->find(haylen::core::ContractValues::fromC(plugin), haylen::core::ContractValues::fromC(screen)).getObject(); });
    }

    [[nodiscard]] static const HaylenPlatformScreenOpenersTable& getTable() noexcept {
        static constexpr HaylenPlatformScreenOpenersTable table{.add = &ScreenOpenersProvider::addEntry, .remove = &ScreenOpenersProvider::removeEntry, .find = &ScreenOpenersProvider::findEntry};
        return table;
    }
};

} // namespace haylen::platform
