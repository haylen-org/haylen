#include "3d/terrain/TerrainMorph3D.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace haylen::terrain3d {

// The coarser chunk keeps every second vertex along both axes. A vertex that it drops lies on the edge between two that it keeps, along its row or its column, or along the diagonal of a coarser cell from the corner of the smallest x and z, which its two triangles share.
graphics3d::MeshData3D TerrainMorph3D::buildMesh(const TerrainLod3D::Samples& samples) {
    graphics3d::MeshData3D data = TerrainLod3D::buildMesh(samples);
    const int vertices = samples.cells + 1;
    for (int j = 0; j < vertices; ++j) {
        for (int i = 0; i < vertices; ++i) {
            const auto vertex = static_cast<std::size_t>(j * vertices + i);
            const auto toward = static_cast<std::size_t>(j % 2 * vertices + i % 2);
            const std::size_t first = vertex - toward;
            const std::size_t second = vertex + toward;
            const float rise = 0.5F * (samples.heights[first] + samples.heights[second]) - samples.heights[vertex];
            data.uv1[vertex] = {rise, packNormal((samples.slopes[first] + samples.slopes[second]) * 0.5F)};
        }
    }

    return data;
}

// Two whole numbers of 12 bits lie exact in the 24 bits of a float.
float TerrainMorph3D::packNormal(math::Vec2 slope) noexcept {
    const math::Vec3 normal = math::Vec3{-slope.x, 1.0F, -slope.y}.getNormalized();
    const float x = std::round((normal.x * 0.5F + 0.5F) * kAxisSteps);
    const float z = std::round((normal.z * 0.5F + 0.5F) * kAxisSteps);
    return x * (kAxisSteps + 1.0F) + z;
}

// The four chunks of the next level take over once the viewer comes within `lodDistance` times the side of this one, whose farthest vertex lies a diagonal further, and its parent once the viewer is as far from it as `lodDistance` times twice the side, so the travel lies between the two and a chunk always takes over in the shape of the one that it replaces.
math::Vec4 TerrainMorph3D::getCustomData(const Terrain3D& terrain, const TerrainLod3D::Chunk& chunk, float lodDistance) noexcept {
    const float edges = static_cast<float>(chunk.stitches + 16 * chunk.finerEdges);
    const float side = static_cast<float>(terrain.getOptions().chunkCells << chunk.level) * terrain.getSpacing();
    if (chunk.level == terrain.getLevelCount() - 1) {
        return {edges, side, kNever, 2.0F * kNever};
    }

    const float end = lodDistance * 2.0F * side;
    const float farthest = lodDistance * side + std::numbers::sqrt2_v<float> * side;
    const float start = std::min(farthest, end * kLatestStart);
    return {edges, side, start, end};
}

std::array<float, TerrainMorph3D::kViewers * 4> TerrainMorph3D::packViewers(std::span<const math::Vec3> viewers) noexcept {
    std::array<float, kViewers * 4> packed{};
    std::size_t count = 0;
    for (std::size_t index = 0; index < viewers.size() && count < kViewers; ++index) {
        const math::Vec3 viewer = viewers[index];
        const std::span<const math::Vec3> before = viewers.first(index);
        if (std::ranges::find(before, viewer) != before.end()) {
            continue;
        }

        const std::span<float> place = std::span(packed).subspan(count * 4, 4);
        place[0] = viewer.x;
        place[1] = viewer.y;
        place[2] = viewer.z;
        place[3] = 1.0F;
        ++count;
    }

    return packed;
}

} // namespace haylen::terrain3d
