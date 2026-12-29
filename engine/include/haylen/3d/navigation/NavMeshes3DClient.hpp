// The command "haylen engine contract" generates this file from `engine/contract/navigation3d.json`, and the digest of the rest of the file is `e70ae18d4d768def11216ccc7082135676036e64da67a1d02b2d596561c06134`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/3d/navigation/Crowd3DClient.hpp"
#include "haylen/3d/navigation/NavMesh3DClient.hpp"
#include "haylen/3d/navigation/NavigationCapabilities3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNavigation3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/DVec3.hpp"

namespace haylen::navigation3d {

// The client of the service `haylen.navigation3d.NavMeshes3D`, which calls the table of its provider. The 3D navigation meshes and crowds that the app holds, which a plugin asks for paths, carves with obstacles and sends agents over. A mesh of a `.navmesh3d` file is the asset type `navMesh3d`, which `haylen.assets.Assets` loads, and a world of nodes holds meshes by their names, each with the crowd of its agents. The engine rebuilds the tiles that changed at the start of every frame and steps the crowds of the worlds, so a plugin calls neither `update` on a mesh nor `step` on the crowd of a world.
class NavMeshes3DClient final {
  public:
    static constexpr std::string_view kName = "haylen.navigation3d.NavMeshes3D";

    NavMeshes3DClient() = default;
    explicit NavMeshes3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenNavigation3DNavMeshes3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] NavMesh3DClient find(std::uint64_t tree, std::string_view name) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->find(self, tree, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "find");
        failure.requireWhole<NavMesh3DClient>(result, kName, "find");
        return NavMesh3DClient(result);
    }

    [[nodiscard]] Crowd3DClient findCrowd(std::uint64_t tree, std::string_view name) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->findCrowd(self, tree, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "findCrowd");
        failure.requireWhole<Crowd3DClient>(result, kName, "findCrowd");
        return Crowd3DClient(result);
    }

    [[nodiscard]] haylen::math::DVec3 getOrigin(std::uint64_t tree, std::string_view name) const {
        HaylenDVec3 result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getOrigin(self, tree, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "getOrigin");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] NavMesh3DClient fromInstance(HaylenInstance instance) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fromInstance(self, instance, &result, failure.getError());
        failure.check(code, kName, "fromInstance");
        failure.requireWhole<NavMesh3DClient>(result, kName, "fromInstance");
        return NavMesh3DClient(result);
    }

    [[nodiscard]] Crowd3DClient crowdFromInstance(HaylenInstance instance) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->crowdFromInstance(self, instance, &result, failure.getError());
        failure.check(code, kName, "crowdFromInstance");
        failure.requireWhole<Crowd3DClient>(result, kName, "crowdFromInstance");
        return Crowd3DClient(result);
    }

    [[nodiscard]] HaylenInstance getInstance(NavMesh3DClient mesh) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, mesh.getObject(), &result, failure.getError());
        failure.check(code, kName, "getInstance");
        return result;
    }

    [[nodiscard]] HaylenInstance getCrowdInstance(Crowd3DClient crowd) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getCrowdInstance(self, crowd.getObject(), &result, failure.getError());
        failure.check(code, kName, "getCrowdInstance");
        return result;
    }

    [[nodiscard]] NavMesh3DClient fromBackend(NavMesh3DClient mesh, const NavigationCapabilities3D& capabilities) const {
        const HaylenNavigation3DNavigationCapabilities3D capabilitiesValue = NavigationCapabilities3D::toC(capabilities);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fromBackend(self, mesh.getObject(), &capabilitiesValue, &result, failure.getError());
        failure.check(code, kName, "fromBackend");
        failure.requireWhole<NavMesh3DClient>(result, kName, "fromBackend");
        return NavMesh3DClient(result);
    }

    void setMesh(std::uint64_t tree, std::string_view name, NavMesh3DClient mesh, const Crowd3DClient::Options& options, haylen::math::DVec3 origin) const {
        const HaylenNavigation3DCrowd3DOptions optionsValue = Crowd3DClient::Options::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setMesh(self, tree, haylen::core::ContractValues::toC(name), mesh.getObject(), &optionsValue, haylen::core::ContractValues::toC(origin), failure.getError());
        failure.check(code, kName, "setMesh");
    }

  private:
    const HaylenNavigation3DNavMeshes3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::navigation3d
