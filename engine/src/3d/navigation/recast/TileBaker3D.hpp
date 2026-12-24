#pragma once

#include <Recast.h>

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "3d/navigation/recast/TileGrid3D.hpp"
#include "3d/navigation/recast/TileLayer3D.hpp"
#include "3d/navigation/recast/TileMesh3D.hpp"
#include "haylen/3d/navigation/NavMeshSettings3D.hpp"
#include "haylen/3d/navigation/SourceGeometry3D.hpp"

namespace haylen::navigation3d::recast {

// Bakes the triangles and volumes of a geometry that touch one column of a grid into the polygons of its tile, or into the layers of its floors for a mesh with obstacles. Each baker keeps its own buffers, so bakers on several threads bake columns side by side.
class TileBaker3D final {
  public:
    struct Column {
        std::vector<TileMesh3D> meshes;
        std::vector<TileLayer3D> layers;
    };

    TileBaker3D(const NavMeshSettings3D& bakeSettings, const TileGrid3D& tileGrid);

    // Throws `std::invalid_argument` for a tile that holds more than its polygons or its floors fit, and `std::runtime_error` when the system runs out of memory.
    [[nodiscard]] Column bake(const SourceGeometry3D& source, std::span<const std::int32_t> triangles, int x, int z);

  private:
    [[noreturn]] static void failMemory(int x, int z);
    [[noreturn]] static void failSize(int x, int z, std::string_view what);
    static void require(bool done, int x, int z);

    // The longest edge that a setting asks for, past every edge that a tile holds, whose square still fits a whole number.
    static constexpr int kMaxEdgeCells = 16384;

    // How many voxels the top of the voxels of a ground reaches above it at most, with room for rounding.
    static constexpr float kVoxelReach = 1.01F;

    // Takes the walkable ground above a height out of the voxels, which stay as ceilings.
    static void closeAbove(rcHeightfield& solid, float height);

    void bakeMesh(rcCompactHeightfield& voxels, int x, int z, Column& column);
    void bakeLayers(const rcCompactHeightfield& voxels, int x, int z, Column& column);

    NavMeshSettings3D settings;
    TileGrid3D grid;
    rcConfig config{};
    float slopeCosine = 1.0F;
    rcContext context{false};
    std::vector<std::int32_t> corners;
    std::vector<std::uint8_t> areas;
};

} // namespace haylen::navigation3d::recast
