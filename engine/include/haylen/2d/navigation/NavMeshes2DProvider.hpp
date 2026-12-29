// The command "haylen engine contract" generates this file from `engine/contract/navigation2d.json`, and the digest of the rest of the file is `2508fde8de44d45691796e89ecbc5be8f2bed62ac1ab65cf9e20459490ab05f2`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/2d/navigation/Crowd2DClient.hpp"
#include "haylen/2d/navigation/NavMesh2DClient.hpp"
#include "haylen/2d/navigation/NavMeshes2DClient.hpp"
#include "haylen/2d/navigation/NavigationCapabilities2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::navigation2d {

// The base of an implementation of `haylen.navigation2d.NavMeshes2D`, whose object fills the table of the contract with the functions of the class.
class NavMeshes2DProvider {
  public:
    virtual ~NavMeshes2DProvider() = default;

    NavMeshes2DProvider(const NavMeshes2DProvider&) = delete;
    NavMeshes2DProvider& operator=(const NavMeshes2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] NavMeshes2DClient getClient() noexcept {
        return NavMeshes2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static NavMeshes2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<NavMeshes2DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] NavMeshes2DClient getInner() const noexcept {
        return NavMeshes2DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual NavMesh2DClient find(std::uint64_t tree, std::string_view name) = 0;
    [[nodiscard]] virtual Crowd2DClient findCrowd(std::uint64_t tree, std::string_view name) = 0;
    [[nodiscard]] virtual NavMesh2DClient fromInstance(HaylenInstance instance) = 0;
    [[nodiscard]] virtual Crowd2DClient crowdFromInstance(HaylenInstance instance) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(NavMesh2DClient mesh) = 0;
    [[nodiscard]] virtual HaylenInstance getCrowdInstance(Crowd2DClient crowd) = 0;
    [[nodiscard]] virtual NavMesh2DClient fromBackend(NavMesh2DClient mesh, const NavigationCapabilities2D& capabilities) = 0;
    virtual void setMesh(std::uint64_t tree, std::string_view name, NavMesh2DClient mesh, const Crowd2DClient::Options& options) = 0;

  protected:
    NavMeshes2DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult findEntry(void* self, uint64_t tree, HaylenString name, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMeshes2DClient::kName, "find", {}}, [&] { *result = static_cast<NavMeshes2DProvider*>(self)->find(tree, haylen::core::ContractValues::fromC(name)).getObject(); });
    }

    static HaylenResult findCrowdEntry(void* self, uint64_t tree, HaylenString name, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMeshes2DClient::kName, "findCrowd", {}}, [&] { *result = static_cast<NavMeshes2DProvider*>(self)->findCrowd(tree, haylen::core::ContractValues::fromC(name)).getObject(); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMeshes2DClient::kName, "fromInstance", {}}, [&] { *result = static_cast<NavMeshes2DProvider*>(self)->fromInstance(instance).getObject(); });
    }

    static HaylenResult crowdFromInstanceEntry(void* self, HaylenInstance instance, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMeshes2DClient::kName, "crowdFromInstance", {}}, [&] { *result = static_cast<NavMeshes2DProvider*>(self)->crowdFromInstance(instance).getObject(); });
    }

    static HaylenResult getInstanceEntry(void* self, HaylenObject mesh, HaylenInstance* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMeshes2DClient::kName, "getInstance", {}}, [&] {
            haylen::core::ContractArguments::require(mesh, NavMeshes2DClient::kName, "getInstance", "mesh");
            *result = static_cast<NavMeshes2DProvider*>(self)->getInstance(NavMesh2DClient(mesh));
        });
        // clang-format on
    }

    static HaylenResult getCrowdInstanceEntry(void* self, HaylenObject crowd, HaylenInstance* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMeshes2DClient::kName, "getCrowdInstance", {}}, [&] {
            haylen::core::ContractArguments::require(crowd, NavMeshes2DClient::kName, "getCrowdInstance", "crowd");
            *result = static_cast<NavMeshes2DProvider*>(self)->getCrowdInstance(Crowd2DClient(crowd));
        });
        // clang-format on
    }

    static HaylenResult fromBackendEntry(void* self, HaylenObject mesh, const HaylenNavigation2DNavigationCapabilities2D* capabilities, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMeshes2DClient::kName, "fromBackend", {{capabilities == nullptr ? nullptr : &capabilities->header, HAYLEN_NAVIGATION2D_NAVIGATION_CAPABILITIES2D_TYPE, "haylen.navigation2d.NavigationCapabilities2D"}}}, [&] {
            haylen::core::ContractChain::requireKnown(capabilities->header.next, static_cast<NavMeshes2DProvider*>(self)->getKnownChains(), NavMeshes2DClient::kName, "fromBackend");
            haylen::core::ContractArguments::require(mesh, NavMeshes2DClient::kName, "fromBackend", "mesh");
            *result = static_cast<NavMeshes2DProvider*>(self)->fromBackend(NavMesh2DClient(mesh), NavigationCapabilities2D::fromC(*capabilities)).getObject();
        });
        // clang-format on
    }

    static HaylenResult setMeshEntry(void* self, uint64_t tree, HaylenString name, HaylenObject mesh, const HaylenNavigation2DCrowd2DOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMeshes2DClient::kName, "setMesh", {{options == nullptr ? nullptr : &options->header, HAYLEN_NAVIGATION2D_CROWD2D_OPTIONS_TYPE, "haylen.navigation2d.Crowd2D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<NavMeshes2DProvider*>(self)->getKnownChains(), NavMeshes2DClient::kName, "setMesh");
            static_cast<NavMeshes2DProvider*>(self)->setMesh(tree, haylen::core::ContractValues::fromC(name), NavMesh2DClient(mesh), Crowd2DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenNavigation2DNavMeshes2DTable& getTable() noexcept {
        static constexpr HaylenNavigation2DNavMeshes2DTable table{.find = &NavMeshes2DProvider::findEntry, .findCrowd = &NavMeshes2DProvider::findCrowdEntry, .fromInstance = &NavMeshes2DProvider::fromInstanceEntry, .crowdFromInstance = &NavMeshes2DProvider::crowdFromInstanceEntry, .getInstance = &NavMeshes2DProvider::getInstanceEntry, .getCrowdInstance = &NavMeshes2DProvider::getCrowdInstanceEntry, .fromBackend = &NavMeshes2DProvider::fromBackendEntry, .setMesh = &NavMeshes2DProvider::setMeshEntry};
        return table;
    }
};

} // namespace haylen::navigation2d
