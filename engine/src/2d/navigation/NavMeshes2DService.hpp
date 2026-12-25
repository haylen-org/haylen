#pragma once

#include <cstdint>
#include <memory>
#include <string_view>
#include <utility>

#include "2d/navigation/ContractNavMesh2D.hpp"
#include "2d/navigation/LentCrowd2D.hpp"
#include "2d/navigation/LentNavMesh2D.hpp"
#include "2d/navigation/WorldMeshes2D.hpp"
#include "haylen/2d/navigation/Crowd2D.hpp"
#include "haylen/2d/navigation/Crowd2DClient.hpp"
#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/2d/navigation/NavMesh2DClient.hpp"
#include "haylen/2d/navigation/NavMeshes2DProvider.hpp"
#include "haylen/2d/navigation/Navigation2DPlugin.hpp"
#include "haylen/2d/navigation/NavigationCapabilities2D.hpp"
#include "navigation/NavMeshesService.hpp"

namespace haylen::navigation2d {

class TreeMeshes2D;

// The types of the navigation meshes of 2D.
struct NavMeshTypes2D {
    using Plugin = Navigation2DPlugin;
    using Provider = NavMeshes2DProvider;
    using NavMesh = NavMesh2D;
    using NavMeshClient = NavMesh2DClient;
    using LentNavMesh = LentNavMesh2D;
    using ContractNavMesh = ContractNavMesh2D;
    using Capabilities = NavigationCapabilities2D;
    using Crowd = Crowd2D;
    using CrowdClient = Crowd2DClient;
    using LentCrowd = LentCrowd2D;
};

// The provider of `haylen.navigation2d.NavMeshes2D`, through which plugins reach the navigation meshes and the crowds of 2D that the app holds, those of the worlds of nodes among them.
class NavMeshes2DService final : public navigation::NavMeshesService<NavMeshTypes2D> {
  public:
    NavMeshes2DService(Navigation2DPlugin& owner, std::shared_ptr<const TreeMeshes2D> trees) noexcept : NavMeshesService(owner), meshes(std::move(trees)) {}

    [[nodiscard]] NavMesh2DClient find(std::uint64_t tree, std::string_view name) override;
    [[nodiscard]] Crowd2DClient findCrowd(std::uint64_t tree, std::string_view name) override;
    void setMesh(std::uint64_t tree, std::string_view name, NavMesh2DClient mesh, const Crowd2DClient::Options& options) override;

  private:
    // Returns the mesh of the name in the world of the tree with its crowd. Throws `core::ContractError` with `HAYLEN_RESULT_NOT_FOUND` for a tree without it.
    [[nodiscard]] std::shared_ptr<const WorldMeshes2D::Place> requirePlace(std::uint64_t tree, std::string_view name) const;

    std::shared_ptr<const TreeMeshes2D> meshes;
};

} // namespace haylen::navigation2d
