// The command "haylen engine contract" generates this file from `engine/contract/navigation2d.json`, and the digest of the rest of the file is `5c5a7794c215e109beff14f0951bbd071cf34c2b6ea257f09a573357afef0935`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/2d/navigation/Crowd2DClient.hpp"
#include "haylen/2d/navigation/NavMesh2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNavigation2D.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::navigation2d {

// The client of the service `haylen.navigation2d.NavMeshes2D`, which calls the table of its provider. The 2D navigation meshes and crowds that the app holds, which a plugin asks for paths, carves with obstacles and sends agents over. A mesh of a `.navmesh2d` file is the asset type `navMesh2d`, which `haylen.assets.Assets` loads. The engine rebuilds the tiles that changed at the start of every frame, so a plugin never calls `update`, and whoever made a crowd steps it.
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

    [[nodiscard]] NavMesh2DClient fromInstance(HaylenInstance instance) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fromInstance(self, instance, &result, failure.getError());
        failure.check(code, kName, "fromInstance");
        failure.require(result, kName, "fromInstance");
        return NavMesh2DClient(result);
    }

    [[nodiscard]] Crowd2DClient crowdFromInstance(HaylenInstance instance) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->crowdFromInstance(self, instance, &result, failure.getError());
        failure.check(code, kName, "crowdFromInstance");
        failure.require(result, kName, "crowdFromInstance");
        return Crowd2DClient(result);
    }

  private:
    const HaylenNavigation2DNavMeshes2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::navigation2d
