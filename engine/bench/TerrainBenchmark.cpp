#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <functional>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/terrain/Terrain3D.hpp"
#include "haylen/3d/terrain/TerrainLod3D.hpp"
#include "haylen/3d/terrain/TerrainScatter3D.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::bench {

// Times terrains on the CPU: picking the chunks of a terrain of 1025 samples on a side for a viewer that flies over it, building the mesh of a chunk, a brush that raises the ground, 100 thousand heights and normals, 10 thousand rays and scattering instances by a density map.
class TerrainBenchmark final {
  public:
    static int run() {
        terrain3d::Terrain3D island({.resolution = kResolution, .size = 1024.0F, .height = 120.0F, .position = {-512.0F, 0.0F, -512.0F}, .chunkCells = 32, .layers = 4, .densityMaps = 1});
        std::vector<float> heights;
        heights.reserve(static_cast<std::size_t>(kResolution) * kResolution);
        for (int row = 0; row < kResolution; ++row) {
            for (int column = 0; column < kResolution; ++column) {
                const float x = static_cast<float>(column) * 0.02F;
                const float z = static_cast<float>(row) * 0.02F;
                heights.push_back(60.0F + 30.0F * std::sin(x) * std::cos(z) + 8.0F * std::sin(x * 4.3F + z * 2.1F));
            }
        }

        island.setHeights(heights);
        static_cast<void>(island.applyBrush({.kind = terrain3d::Terrain3D::BrushKind::Density, .center = {0.0F, 0.0F}, .radius = 300.0F, .strength = 0.6F, .falloff = 0.3F}));
        std::printf("%-56s %12s %8s\n", "Scene", "Average ms", "Runs");

        const std::array tiles{terrain3d::TerrainLod3D::Tile{.terrain = &island}};
        terrain3d::TerrainLod3D lod;
        float flight = 0.0F;
        std::size_t chunks = 0;
        // clang-format off
        measure("Pick the chunks for a viewer that flies over the terrain", 1000, [&] {
            flight += 0.5F;
            chunks = lod.select(tiles, {std::sin(flight * 0.01F) * 400.0F, 90.0F, std::cos(flight * 0.013F) * 400.0F}, {}).size();
        });
        // clang-format on
        std::printf("%-56s %12zu\n", "Chunks picked for the viewer", chunks);

        const terrain3d::TerrainLod3D::Chunk chunk = lod.select(tiles, {0.0F, 90.0F, 0.0F}, {}).front();
        measure("Build the mesh of a chunk of 32 cells", 500, [&] { static_cast<void>(terrain3d::TerrainLod3D::buildMesh(tiles, chunk)); });

        // clang-format off
        measure("Raise the ground under a brush of 16 meters", 500, [&] {
            static_cast<void>(island.applyBrush({.kind = terrain3d::Terrain3D::BrushKind::Raise, .center = {10.0F, -20.0F}, .radius = 16.0F, .strength = 0.01F}));
        });
        // clang-format on

        float sum = 0.0F;
        // clang-format off
        measure("100 thousand heights and normals", 20, [&] {
            for (int index = 0; index < 100000; ++index) {
                const float x = static_cast<float>(index % 1000) - 500.0F;
                const float z = static_cast<float>(index / 1000) * 10.0F - 500.0F;
                sum += island.getHeight(x, z).value_or(0.0F) + island.getNormal(x, z).value_or(math::Vec3{}).y;
            }
        });
        // clang-format on

        int hits = 0;
        // clang-format off
        measure("10 thousand rays down a slant", 20, [&] {
            for (int index = 0; index < 10000; ++index) {
                const math::Vec3 origin{static_cast<float>(index % 100) * 9.0F - 450.0F, 300.0F, static_cast<float>(index / 100) * 9.0F - 450.0F};
                hits += island.raycast({.origin = origin, .direction = math::Vec3{0.3F, -1.0F, 0.2F}.getNormalized()}) ? 1 : 0;
            }
        });
        // clang-format on

        std::vector<terrain3d::TerrainScatter3D::Instance> instances;
        // clang-format off
        measure("Scatter instances every 2 meters by a density map", 10, [&] {
            instances.clear();
            terrain3d::TerrainScatter3D::scatter(island, {.spacing = 2.0F, .minScale = 0.8F, .maxScale = 1.2F, .maxSlope = 0.8F}, instances);
        });
        // clang-format on
        std::printf("%-56s %12zu\n", "Instances scattered", instances.size());
        std::printf("%-56s %12d\n", "Rays that hit the ground", hits);
        std::printf("%-56s %12.4f\n", "Average of the heights and normals read", static_cast<double>(sum) / 2100000.0);
        return 0;
    }

  private:
    static constexpr int kResolution = 1025;

    static void measure(const char* name, int runs, const std::function<void()>& work) {
        work();
        const auto start = std::chrono::steady_clock::now();
        for (int run = 0; run < runs; ++run) {
            work();
        }

        const double total = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        std::printf("%-56s %12.4f %8d\n", name, total / runs, runs);
    }
};

} // namespace haylen::bench

int main() {
    return haylen::bench::TerrainBenchmark::run();
}
