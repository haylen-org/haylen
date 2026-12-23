#include <gtest/gtest.h>

#include <bit>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "haylen/3d/procedural/DistanceField3D.hpp"
#include "haylen/3d/procedural/Erosion3D.hpp"
#include "haylen/3d/procedural/Geometry3D.hpp"
#include "haylen/3d/procedural/SurfaceExtraction3D.hpp"
#include "haylen/3d/procedural/SurfaceScatter3D.hpp"
#include "haylen/3d/procedural/TileGrid3D.hpp"
#include "haylen/3d/procedural/VoxelMesher3D.hpp"
#include "haylen/3d/procedural/VoxelVolume3D.hpp"
#include "haylen/3d/procedural/WaveFunctionCollapse3D.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/math/Noise2D.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::procedural3d {

// Holds the hash of what each generator of 3D content makes from one seed, which is the same to the bit on every platform, so the players of a game with one seed walk through one world.
class GeneratorHashes3DTest : public ::testing::Test {
  protected:
    struct Generator {
        std::string_view name{};
        std::uint64_t hash = 0;
        std::uint64_t (*generate)() = nullptr;
    };

    static void mix(core::Fnv1a<std::uint64_t>& hash, float value) {
        hash.mix(std::uint64_t{std::bit_cast<std::uint32_t>(value)});
    }

    static void mix(core::Fnv1a<std::uint64_t>& hash, math::Vec3 value) {
        mix(hash, value.x);
        mix(hash, value.y);
        mix(hash, value.z);
    }

    static std::uint64_t hashGeometry(const Geometry3D& geometry) {
        core::Fnv1a<std::uint64_t> hash;
        for (std::size_t vertex = 0; vertex < geometry.positions.size(); ++vertex) {
            mix(hash, geometry.positions[vertex]);
            mix(hash, geometry.normals[vertex]);
        }
        for (const math::Color& color : geometry.colors) {
            mix(hash, {color.r, color.g, color.b});
        }
        for (const std::uint32_t index : geometry.indices) {
            hash.mix(std::uint64_t{index});
        }
        return hash.getValue();
    }

    static std::uint64_t hashSurface(SurfaceExtraction3D::Method method) {
        DistanceField3D field({.width = 33, .height = 25, .depth = 29, .spacing = 0.3F, .origin = {-5.0F, -4.0F, -4.0F}, .band = 2.0F});
        field.apply({.shape = {.kind = DistanceField3D::ShapeKind::Plane, .center = {0.0F, -1.0F, 0.0F}, .rotation = math::Quat::fromAxisAngle({1.0F, 0.0F, 0.0F}, 0.2F), .relief = DistanceField3D::Relief{.seed = 11, .frequency = 0.4F, .amplitude = 1.2F}}});
        field.apply({.shape = {.kind = DistanceField3D::ShapeKind::Torus, .center = {0.5F, 0.5F, 0.0F}, .radius = 2.0F, .tube = 0.6F}, .blend = 1.0F, .color = math::Color{0.8F, 0.3F, 0.1F, 1.0F}});
        field.apply({.operation = DistanceField3D::Operation::Subtract, .shape = {.kind = DistanceField3D::ShapeKind::Noise, .level = 0.35F, .relief = DistanceField3D::Relief{.seed = 5, .frequency = 0.5F, .amplitude = 2.0F}}});
        return hashGeometry(SurfaceExtraction3D::extract(field, {.method = method}));
    }

    static std::uint64_t hashVoxels() {
        VoxelVolume3D volume({.voxelSize = 0.5F, .chunkSize = 8, .origin = {-3.0F, 1.0F, 2.0F}});
        volume.fill({-4, 0, -4}, {11, 9, 11}, 1);
        volume.fillVeins({.low = {-4, 0, -4}, .high = {11, 9, 11}, .level = 0.15F, .seed = 7, .frequency = 0.45F});
        volume.fillVeins({.low = {-4, 0, -4}, .high = {11, 9, 11}, .block = 2, .replaces = VoxelVolume3D::Block{1}, .level = 0.3F, .seed = 8, .frequency = 0.8F});
        const std::vector<VoxelMesher3D::Kind> kinds{{0, 1, 0, {0.4F, 0.35F, 0.3F, 1.0F}}, {2, 2, 2}};
        core::Fnv1a<std::uint64_t> hash;
        for (const spatial3d::Cell& chunk : volume.takeChanges()) {
            hash.mix(hashGeometry(VoxelMesher3D::build(volume.copySection(chunk), {.kinds = kinds})));
        }
        return hash.getValue();
    }

    static std::uint64_t hashErosion() {
        const Erosion3D::Grid grid{.width = 65, .depth = 49, .spacing = 1.5F};
        const math::Noise2D noise(5);
        std::vector<float> heights;
        for (int z = 0; z < grid.depth; ++z) {
            for (int x = 0; x < grid.width; ++x) {
                heights.push_back(noise.fractal(static_cast<float>(x) * 0.03F, static_cast<float>(z) * 0.03F, 5, 2.0F, 0.5F) * 25.0F);
            }
        }

        static_cast<void>(Erosion3D::erode(heights, grid, {.rain = Erosion3D::Rain{.seed = 9, .drops = 5000}, .slides = Erosion3D::Slides{}}));
        core::Fnv1a<std::uint64_t> hash;
        for (const float height : heights) {
            mix(hash, height);
        }
        return hash.getValue();
    }

    static std::uint64_t hashTiles() {
        const WaveFunctionCollapse3D::Rules rules = WaveFunctionCollapse3D::Rules::fromSides({
            .tiles = {{.sides = {"grass", "air", "grass", "grass", "ground", "grass"}, .weight = 3.0F}, {.sides = {"road", "air", "grass", "road", "ground", "grass"}, .turns = 2}, {.sides = {"road", "air", "road", "grass", "ground", "grass"}, .turns = 4, .weight = 0.7F}, {.sides = {"air", "air", "air", "air", "air", "air"}}},
        });
        math::Random random(21);
        const std::optional<TileGrid3D> grid = WaveFunctionCollapse3D::generate(rules, {.width = 24, .height = 2, .depth = 24, .periodic = {true, false, true}, .border = {"", "", "", "", "ground", ""}}, random);
        core::Fnv1a<std::uint64_t> hash;
        for (const TileGrid3D::Tile& tile : grid.value().getTiles()) {
            hash.mix(static_cast<std::uint64_t>(tile.tile * TileGrid3D::kTurns + tile.turns));
        }
        return hash.getValue();
    }

    static std::uint64_t hashScatter() {
        const math::Noise2D noise(6);
        std::vector<float> heights;
        for (int z = 0; z < 33; ++z) {
            for (int x = 0; x < 41; ++x) {
                heights.push_back(noise.fractal(static_cast<float>(x) * 0.07F, static_cast<float>(z) * 0.07F, 4, 2.0F, 0.5F) * 6.0F);
            }
        }

        math::Random random(14);
        const auto surface = SurfaceScatter3D::Surface::fromHeights(heights, 41, 33, 1.0F, {-20.0F, 0.0F, -16.0F});
        core::Fnv1a<std::uint64_t> hash;
        for (const SurfaceScatter3D::Instance& instance : SurfaceScatter3D::generate(surface, {.method = SurfaceScatter3D::Method::Poisson, .spacing = 0.8F, .weights = {2.0F, 1.0F}, .maxSlope = 0.7F, .minScale = 0.7F, .maxScale = 1.3F, .alignToNormal = true}, random)) {
            hash.mix(std::uint64_t{instance.type});
            mix(hash, instance.position);
            mix(hash, {instance.rotation.x, instance.rotation.y, instance.rotation.z});
            mix(hash, instance.scale);
        }
        return hash.getValue();
    }

    static std::uint64_t hashRandomPlaces() {
        math::Random random(17);
        core::Fnv1a<std::uint64_t> hash;
        for (int place = 0; place < 2000; ++place) {
            mix(hash, random.onSphere(2.0F));
            mix(hash, random.inSphere(2.0F));
            mix(hash, random.inCone({0.3F, 1.0F, -0.2F}, 0.6F));
        }
        return hash.getValue();
    }
};

TEST_F(GeneratorHashes3DTest, EveryGeneratorMakesTheSameContentOnEveryPlatform) {
    // clang-format off
    const std::vector<Generator> generators{
        {"marchingCubes", 10585232415504699783U, [] { return hashSurface(SurfaceExtraction3D::Method::MarchingCubes); }},
        {"surfaceNets", 9496058121857484503U, [] { return hashSurface(SurfaceExtraction3D::Method::SurfaceNets); }},
        {"voxels", 13189266123697929146U, [] { return hashVoxels(); }},
        {"erosion", 11247796265540141460U, [] { return hashErosion(); }},
        {"waveFunctionCollapse", 10648397272044988424U, [] { return hashTiles(); }},
        {"scatter", 17758116603083315317U, [] { return hashScatter(); }},
        {"randomPlaces", 10640086064328489547U, [] { return hashRandomPlaces(); }},
    };
    // clang-format on
    for (const Generator& generator : generators) {
        SCOPED_TRACE(generator.name);
        EXPECT_EQ(generator.generate(), generator.hash);
    }
}

} // namespace haylen::procedural3d
