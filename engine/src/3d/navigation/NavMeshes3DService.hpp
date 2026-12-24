#pragma once

#include <cstdint>
#include <memory>
#include <string_view>
#include <utility>

#include "3d/navigation/LentCrowd3D.hpp"
#include "3d/navigation/LentNavMesh3D.hpp"
#include "3d/navigation/WorldMeshes3D.hpp"
#include "haylen/3d/navigation/Crowd3D.hpp"
#include "haylen/3d/navigation/Crowd3DClient.hpp"
#include "haylen/3d/navigation/NavMesh3D.hpp"
#include "haylen/3d/navigation/NavMesh3DClient.hpp"
#include "haylen/3d/navigation/NavMeshes3DProvider.hpp"
#include "haylen/math/DVec3.hpp"
#include "navigation/NavMeshesService.hpp"

namespace haylen::navigation3d {

class TreeMeshes3D;

// The types of the navigation meshes of 3D.
struct NavMeshTypes3D {
    using Provider = NavMeshes3DProvider;
    using NavMesh = NavMesh3D;
    using NavMeshClient = NavMesh3DClient;
    using LentNavMesh = LentNavMesh3D;
    using Crowd = Crowd3D;
    using CrowdClient = Crowd3DClient;
    using LentCrowd = LentCrowd3D;
};

// The provider of `haylen.navigation3d.NavMeshes3D`, through which plugins reach the navigation meshes and the crowds of 3D that the app holds, those of the worlds of nodes among them.
class NavMeshes3DService final : public navigation::NavMeshesService<NavMeshTypes3D> {
  public:
    explicit NavMeshes3DService(std::shared_ptr<const TreeMeshes3D> trees) noexcept : meshes(std::move(trees)) {}

    [[nodiscard]] NavMesh3DClient find(std::uint64_t tree, std::string_view name) override;
    [[nodiscard]] Crowd3DClient findCrowd(std::uint64_t tree, std::string_view name) override;
    [[nodiscard]] math::DVec3 getOrigin(std::uint64_t tree, std::string_view name) override;

  private:
    // Returns the mesh of the name in the world of the tree with its crowd and its origin. Throws `core::ContractError` with `HAYLEN_RESULT_NOT_FOUND` for a tree without it.
    [[nodiscard]] std::shared_ptr<const WorldMeshes3D::Place> require(std::uint64_t tree, std::string_view name) const;

    std::shared_ptr<const TreeMeshes3D> meshes;
};

} // namespace haylen::navigation3d
