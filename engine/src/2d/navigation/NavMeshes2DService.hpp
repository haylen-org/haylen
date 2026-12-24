#pragma once

#include "2d/navigation/ContractNavMesh2D.hpp"
#include "2d/navigation/LentCrowd2D.hpp"
#include "2d/navigation/LentNavMesh2D.hpp"
#include "haylen/2d/navigation/Crowd2D.hpp"
#include "haylen/2d/navigation/Crowd2DClient.hpp"
#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/2d/navigation/NavMesh2DClient.hpp"
#include "haylen/2d/navigation/NavMeshes2DProvider.hpp"
#include "haylen/2d/navigation/Navigation2DPlugin.hpp"
#include "haylen/2d/navigation/NavigationCapabilities2D.hpp"
#include "navigation/NavMeshesService.hpp"

namespace haylen::navigation2d {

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

// The provider of `haylen.navigation2d.NavMeshes2D`, through which plugins reach the navigation meshes and the crowds of 2D that the app holds.
class NavMeshes2DService final : public navigation::NavMeshesService<NavMeshTypes2D> {
  public:
    using NavMeshesService::NavMeshesService;
};

} // namespace haylen::navigation2d
