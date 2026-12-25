// The command "haylen engine contract" generates this file from `engine/contract/navigation2d.json`, and the digest of the rest of the file is `cd3b4d1ab18c32c9b4b7d8b48f742a65c9846e2ff0542486b65612b17145af8f`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/2d/navigation/Crowd2DClient.hpp"
#include "haylen/2d/navigation/NavMesh2DClient.hpp"
#include "haylen/2d/navigation/NavigationCapabilities2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNavigation2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::navigation2d {

// The client of the service `haylen.navigation2d.NavMeshes2D`, which calls the table of its provider. The 2D navigation meshes and crowds that the app holds, which a plugin asks for paths, carves with obstacles and sends agents over. A mesh of a `.navmesh2d` file is the asset type `navMesh2d`, which `haylen.assets.Assets` loads. A world of nodes holds meshes by their names, each with the crowd of its agents. The engine rebuilds the tiles that changed at the start of every frame and steps the crowds of the worlds, so a plugin calls neither `update` on a mesh nor `step` on the crowd of a world.
class NavMeshes2DClient final {
  public:
    static constexpr std::string_view kName = "haylen.navigation2d.NavMeshes2D";

    NavMeshes2DClient() = default;
    explicit NavMeshes2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenNavigation2DNavMeshes2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] NavMesh2DClient find(std::uint64_t tree, std::string_view name) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->find(self, tree, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "find");
        failure.requireWhole<NavMesh2DClient>(result, kName, "find");
        return NavMesh2DClient(result);
    }

    [[nodiscard]] Crowd2DClient findCrowd(std::uint64_t tree, std::string_view name) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->findCrowd(self, tree, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "findCrowd");
        failure.requireWhole<Crowd2DClient>(result, kName, "findCrowd");
        return Crowd2DClient(result);
    }

    [[nodiscard]] NavMesh2DClient fromInstance(HaylenInstance instance) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fromInstance(self, instance, &result, failure.getError());
        failure.check(code, kName, "fromInstance");
        failure.requireWhole<NavMesh2DClient>(result, kName, "fromInstance");
        return NavMesh2DClient(result);
    }

    [[nodiscard]] Crowd2DClient crowdFromInstance(HaylenInstance instance) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->crowdFromInstance(self, instance, &result, failure.getError());
        failure.check(code, kName, "crowdFromInstance");
        failure.requireWhole<Crowd2DClient>(result, kName, "crowdFromInstance");
        return Crowd2DClient(result);
    }

    [[nodiscard]] HaylenInstance getInstance(NavMesh2DClient mesh) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, mesh.getObject(), &result, failure.getError());
        failure.check(code, kName, "getInstance");
        return result;
    }

    [[nodiscard]] HaylenInstance getCrowdInstance(Crowd2DClient crowd) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getCrowdInstance(self, crowd.getObject(), &result, failure.getError());
        failure.check(code, kName, "getCrowdInstance");
        return result;
    }

    [[nodiscard]] NavMesh2DClient fromBackend(NavMesh2DClient mesh, const NavigationCapabilities2D& capabilities) const {
        const HaylenNavigation2DNavigationCapabilities2D capabilitiesValue = NavigationCapabilities2D::toC(capabilities);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fromBackend(self, mesh.getObject(), &capabilitiesValue, &result, failure.getError());
        failure.check(code, kName, "fromBackend");
        failure.requireWhole<NavMesh2DClient>(result, kName, "fromBackend");
        return NavMesh2DClient(result);
    }

    void setMesh(std::uint64_t tree, std::string_view name, NavMesh2DClient mesh, const Crowd2DClient::Options& options) const {
        const HaylenNavigation2DCrowd2DOptions optionsValue = Crowd2DClient::Options::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setMesh(self, tree, haylen::core::ContractValues::toC(name), mesh.getObject(), &optionsValue, failure.getError());
        failure.check(code, kName, "setMesh");
    }

  private:
    const HaylenNavigation2DNavMeshes2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::navigation2d
