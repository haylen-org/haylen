#pragma once

#include <array>
#include <cstddef>
#include <span>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/terrain/Terrain3D.hpp"
#include "haylen/3d/terrain/TerrainLod3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::terrain3d {

// What the terrain surface shader needs to move the chunks of a terrain into the shape of the next coarser level before it takes their place, so no change of level shows. Each vertex carries how far it rises to the surface of the coarser chunk, each instance the distances to the viewer between which its vertices travel there, and the material the viewers of the frame.
class TerrainMorph3D final {
  public:
    // The viewers that the material holds, the nearest of which decides how far each vertex travelled.
    static constexpr std::size_t kViewers = 4;

    // Makes the mesh of a chunk whose vertices carry in `uv1` their rise in meters to the surface of the next coarser level and the normal there.
    [[nodiscard]] static graphics3d::MeshData3D buildMesh(const TerrainLod3D::Samples& samples);

    // The custom data of the instance of a chunk: its edges that meet a coarser chunk plus 16 times those that meet a finer one, its side in meters and the distances where the travel starts and ends. A chunk of the coarsest level keeps its shape, since its travel starts further than any viewer stands.
    [[nodiscard]] static math::Vec4 getCustomData(const Terrain3D& terrain, const TerrainLod3D::Chunk& chunk, float lodDistance) noexcept;

    // The viewers as the uniform of the material holds them, each different place once with 1 in its fourth number.
    [[nodiscard]] static std::array<float, kViewers * 4> packViewers(std::span<const math::Vec3> viewers) noexcept;

  private:
    [[nodiscard]] static float packNormal(math::Vec2 slope) noexcept;

    // The largest number of the 12 bits that hold an axis of a normal.
    static constexpr float kAxisSteps = 4095.0F;

    // The largest share of the distance where the travel ends at which it starts, which a small `lodDistance` reaches.
    static constexpr float kLatestStart = 0.95F;

    // The distance in meters where the travel of a chunk that never travels starts.
    static constexpr float kNever = 1e12F;
};

} // namespace haylen::terrain3d
