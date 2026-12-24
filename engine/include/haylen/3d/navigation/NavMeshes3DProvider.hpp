// The command "haylen engine contract" generates this file from `engine/contract/navigation3d.json`, and the digest of the rest of the file is `763ab6af5ea907219097de495ddaed8ed861e00b5cb5e87dfc7c7a05074c19be`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/navigation/Crowd3DClient.hpp"
#include "haylen/3d/navigation/NavMesh3DClient.hpp"
#include "haylen/3d/navigation/NavMeshes3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/DVec3.hpp"

namespace haylen::navigation3d {

// The base of an implementation of `haylen.navigation3d.NavMeshes3D`, whose object fills the table of the contract with the functions of the class.
class NavMeshes3DProvider {
  public:
    virtual ~NavMeshes3DProvider() = default;

    NavMeshes3DProvider(const NavMeshes3DProvider&) = delete;
    NavMeshes3DProvider& operator=(const NavMeshes3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] NavMeshes3DClient getClient() noexcept {
        return NavMeshes3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static NavMeshes3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<NavMeshes3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual NavMesh3DClient find(std::uint64_t tree, std::string_view name) = 0;
    [[nodiscard]] virtual Crowd3DClient findCrowd(std::uint64_t tree, std::string_view name) = 0;
    [[nodiscard]] virtual haylen::math::DVec3 getOrigin(std::uint64_t tree, std::string_view name) = 0;
    [[nodiscard]] virtual NavMesh3DClient fromInstance(HaylenInstance instance) = 0;
    [[nodiscard]] virtual Crowd3DClient crowdFromInstance(HaylenInstance instance) = 0;

  protected:
    NavMeshes3DProvider() = default;

  private:
    static HaylenResult findEntry(void* self, uint64_t tree, HaylenString name, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMeshes3DClient::kName, "find", {}}, [&] { *result = static_cast<NavMeshes3DProvider*>(self)->find(tree, haylen::core::ContractValues::fromC(name)).getObject(); });
    }

    static HaylenResult findCrowdEntry(void* self, uint64_t tree, HaylenString name, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMeshes3DClient::kName, "findCrowd", {}}, [&] { *result = static_cast<NavMeshes3DProvider*>(self)->findCrowd(tree, haylen::core::ContractValues::fromC(name)).getObject(); });
    }

    static HaylenResult getOriginEntry(void* self, uint64_t tree, HaylenString name, HaylenDVec3* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMeshes3DClient::kName, "getOrigin", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<NavMeshes3DProvider*>(self)->getOrigin(tree, haylen::core::ContractValues::fromC(name))); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMeshes3DClient::kName, "fromInstance", {}}, [&] { *result = static_cast<NavMeshes3DProvider*>(self)->fromInstance(instance).getObject(); });
    }

    static HaylenResult crowdFromInstanceEntry(void* self, HaylenInstance instance, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMeshes3DClient::kName, "crowdFromInstance", {}}, [&] { *result = static_cast<NavMeshes3DProvider*>(self)->crowdFromInstance(instance).getObject(); });
    }

    [[nodiscard]] static const HaylenNavigation3DNavMeshes3DTable& getTable() noexcept {
        static constexpr HaylenNavigation3DNavMeshes3DTable table{.find = &NavMeshes3DProvider::findEntry, .findCrowd = &NavMeshes3DProvider::findCrowdEntry, .getOrigin = &NavMeshes3DProvider::getOriginEntry, .fromInstance = &NavMeshes3DProvider::fromInstanceEntry, .crowdFromInstance = &NavMeshes3DProvider::crowdFromInstanceEntry};
        return table;
    }
};

} // namespace haylen::navigation3d
