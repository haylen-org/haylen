// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `73ca0c55d22b7014e67f0373c946641d17b180cb8941dd888628eb8ffdf3d709`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/2d/physics/WorldHelper2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::physics2d {

// The base of an implementation of `haylen.physics2d.WorldHelper2D`, whose object fills the table of the contract with the functions of the class.
class WorldHelper2DProvider {
  public:
    virtual ~WorldHelper2DProvider() = default;

    WorldHelper2DProvider(const WorldHelper2DProvider&) = delete;
    WorldHelper2DProvider& operator=(const WorldHelper2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] WorldHelper2DClient getClient() noexcept {
        return WorldHelper2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static WorldHelper2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<WorldHelper2DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void saveState(HaylenSink bytes) noexcept = 0;
    [[nodiscard]] virtual std::uint64_t restoreState(std::span<const std::byte> state) = 0;
    [[nodiscard]] virtual std::uint64_t hashLayout(std::uint64_t hash) noexcept = 0;
    [[nodiscard]] virtual std::uint64_t hashState(std::uint64_t hash) noexcept = 0;

  protected:
    WorldHelper2DProvider() = default;

  private:
    static void saveStateEntry(void* self, HaylenSink bytes) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WorldHelper2DClient::kName, "saveState", {}}, [&]() noexcept { static_cast<WorldHelper2DProvider*>(self)->saveState(bytes); });
    }

    static HaylenResult restoreStateEntry(void* self, HaylenBytes state, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WorldHelper2DClient::kName, "restoreState", {}}, [&] { *result = static_cast<WorldHelper2DProvider*>(self)->restoreState(haylen::core::ContractValues::fromC(state)); });
    }

    static uint64_t hashLayoutEntry(void* self, uint64_t hash) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WorldHelper2DClient::kName, "hashLayout", {}}, [&]() noexcept { return static_cast<WorldHelper2DProvider*>(self)->hashLayout(hash); });
    }

    static uint64_t hashStateEntry(void* self, uint64_t hash) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WorldHelper2DClient::kName, "hashState", {}}, [&]() noexcept { return static_cast<WorldHelper2DProvider*>(self)->hashState(hash); });
    }

    [[nodiscard]] static const HaylenPhysics2DWorldHelper2DTable& getTable() noexcept {
        static constexpr HaylenPhysics2DWorldHelper2DTable table{.saveState = &WorldHelper2DProvider::saveStateEntry, .restoreState = &WorldHelper2DProvider::restoreStateEntry, .hashLayout = &WorldHelper2DProvider::hashLayoutEntry, .hashState = &WorldHelper2DProvider::hashStateEntry};
        return table;
    }
};

} // namespace haylen::physics2d
