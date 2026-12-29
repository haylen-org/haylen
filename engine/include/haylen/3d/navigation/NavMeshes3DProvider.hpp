// The command "haylen engine contract" generates this file from `engine/contract/navigation3d.json`, and the digest of the rest of the file is `9261797b36b1e1b74e211bff037c7ea363c9b78b3b0bd1c030c835c1472af31b`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/navigation/Crowd3DClient.hpp"
#include "haylen/3d/navigation/NavMesh3DClient.hpp"
#include "haylen/3d/navigation/NavMeshes3DClient.hpp"
#include "haylen/3d/navigation/NavigationCapabilities3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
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

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] NavMeshes3DClient getInner() const noexcept {
        return NavMeshes3DClient(inner);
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
    [[nodiscard]] virtual HaylenInstance getInstance(NavMesh3DClient mesh) = 0;
    [[nodiscard]] virtual HaylenInstance getCrowdInstance(Crowd3DClient crowd) = 0;
    [[nodiscard]] virtual NavMesh3DClient fromBackend(NavMesh3DClient mesh, const NavigationCapabilities3D& capabilities) = 0;
    virtual void setMesh(std::uint64_t tree, std::string_view name, NavMesh3DClient mesh, const Crowd3DClient::Options& options, haylen::math::DVec3 origin) = 0;

  protected:
    NavMeshes3DProvider() = default;

  private:
    HaylenObject inner{};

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

    static HaylenResult getInstanceEntry(void* self, HaylenObject mesh, HaylenInstance* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMeshes3DClient::kName, "getInstance", {}}, [&] {
            haylen::core::ContractArguments::require(mesh, NavMeshes3DClient::kName, "getInstance", "mesh");
            *result = static_cast<NavMeshes3DProvider*>(self)->getInstance(NavMesh3DClient(mesh));
        });
        // clang-format on
    }

    static HaylenResult getCrowdInstanceEntry(void* self, HaylenObject crowd, HaylenInstance* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMeshes3DClient::kName, "getCrowdInstance", {}}, [&] {
            haylen::core::ContractArguments::require(crowd, NavMeshes3DClient::kName, "getCrowdInstance", "crowd");
            *result = static_cast<NavMeshes3DProvider*>(self)->getCrowdInstance(Crowd3DClient(crowd));
        });
        // clang-format on
    }

    static HaylenResult fromBackendEntry(void* self, HaylenObject mesh, const HaylenNavigation3DNavigationCapabilities3D* capabilities, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMeshes3DClient::kName, "fromBackend", {{capabilities == nullptr ? nullptr : &capabilities->header, HAYLEN_NAVIGATION3D_NAVIGATION_CAPABILITIES3D_TYPE, "haylen.navigation3d.NavigationCapabilities3D"}}}, [&] {
            haylen::core::ContractChain::requireKnown(capabilities->header.next, static_cast<NavMeshes3DProvider*>(self)->getKnownChains(), NavMeshes3DClient::kName, "fromBackend");
            haylen::core::ContractArguments::require(mesh, NavMeshes3DClient::kName, "fromBackend", "mesh");
            *result = static_cast<NavMeshes3DProvider*>(self)->fromBackend(NavMesh3DClient(mesh), NavigationCapabilities3D::fromC(*capabilities)).getObject();
        });
        // clang-format on
    }

    static HaylenResult setMeshEntry(void* self, uint64_t tree, HaylenString name, HaylenObject mesh, const HaylenNavigation3DCrowd3DOptions* options, HaylenDVec3 origin, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMeshes3DClient::kName, "setMesh", {{options == nullptr ? nullptr : &options->header, HAYLEN_NAVIGATION3D_CROWD3D_OPTIONS_TYPE, "haylen.navigation3d.Crowd3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<NavMeshes3DProvider*>(self)->getKnownChains(), NavMeshes3DClient::kName, "setMesh");
            static_cast<NavMeshes3DProvider*>(self)->setMesh(tree, haylen::core::ContractValues::fromC(name), NavMesh3DClient(mesh), Crowd3DClient::Options::fromC(*options), haylen::core::ContractValues::fromC(origin));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenNavigation3DNavMeshes3DTable& getTable() noexcept {
        static constexpr HaylenNavigation3DNavMeshes3DTable table{.find = &NavMeshes3DProvider::findEntry, .findCrowd = &NavMeshes3DProvider::findCrowdEntry, .getOrigin = &NavMeshes3DProvider::getOriginEntry, .fromInstance = &NavMeshes3DProvider::fromInstanceEntry, .crowdFromInstance = &NavMeshes3DProvider::crowdFromInstanceEntry, .getInstance = &NavMeshes3DProvider::getInstanceEntry, .getCrowdInstance = &NavMeshes3DProvider::getCrowdInstanceEntry, .fromBackend = &NavMeshes3DProvider::fromBackendEntry, .setMesh = &NavMeshes3DProvider::setMeshEntry};
        return table;
    }
};

} // namespace haylen::navigation3d
