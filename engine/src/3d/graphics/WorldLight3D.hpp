#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "3d/graphics/EnvironmentBaker3D.hpp"
#include "3d/graphics/LightLayers3D.hpp"
#include "3d/graphics/LightProbeGrids3D.hpp"
#include "3d/graphics/LightmapBakes3D.hpp"
#include "3d/graphics/LiveProbes3D.hpp"
#include "3d/graphics/RadianceVolumes3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"

namespace haylen::graphics3d {

// Keeps what lights a world and no view alone: the scenes that rays meet, the volumes of voxels and the lightmaps that bake.
class WorldLight3D final {
  public:
    // The parts that this one reads.
    struct Parts {
        RendererState3D& shared;
        EnvironmentBaker3D& environments;
        LightLayers3D& lightLayers;
        LightProbeGrids3D& lightProbeGrids;
        RadianceVolumes3D& radianceVolumes;
        LightmapBakes3D& lightmapBakes;
    };

    explicit WorldLight3D(const Parts& parts) noexcept : shared(parts.shared), environments(parts.environments), lightLayers(parts.lightLayers), lightProbeGrids(parts.lightProbeGrids), radianceVolumes(parts.radianceVolumes), lightmapBakes(parts.lightmapBakes) {}

    void forgetScenes();
    void showApp(bool shown);
    void updateScenes();

    // Takes the sky and the lights of the world of the lightmap that bakes, as they reach the place of its mesh.
    void takeBakeSky();
    void updateLightmapBake();

    [[nodiscard]] bool getAppShown() const noexcept {
        return appShown;
    }

  private:
    void planVoxels(std::string_view untracedReason);

    RendererState3D& shared;
    EnvironmentBaker3D& environments;
    LightLayers3D& lightLayers;
    LightProbeGrids3D& lightProbeGrids;
    RadianceVolumes3D& radianceVolumes;
    LightmapBakes3D& lightmapBakes;
    std::optional<TraceMeshes3D> traceMeshes;

    // The lights of a world as each view that traces it sees them, while its scene takes them, and the worlds of the frame whose grids of light probes follow them.
    std::vector<std::span<const lighting3d::Light3D>> tracedLights;
    std::vector<LiveProbes3D::World> probeWorlds;
    std::uint64_t scenesMade = 0;

    // Whether the app showed its first complete frame.
    bool appShown = false;

    // The lights and the sky that the paths of the lightmaps that bake meet, and whether that sky still draws.
    std::vector<lighting3d::Light3D> bakeLights;
    std::optional<LightmapBakes3D::Sky> bakeSky;
    bool bakeSkyWaits = false;
};

} // namespace haylen::graphics3d
