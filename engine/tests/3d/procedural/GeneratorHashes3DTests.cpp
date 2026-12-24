#include <gtest/gtest.h>

#include <bit>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "3d/procedural/manifold/ManifoldBoolean3D.hpp"
#include "haylen/3d/graphics/MeshBooleans3D.hpp"
#include "haylen/3d/procedural/BuildingMesher3D.hpp"
#include "haylen/3d/procedural/CityLayout3D.hpp"
#include "haylen/3d/procedural/DistanceField3D.hpp"
#include "haylen/3d/procedural/Erosion3D.hpp"
#include "haylen/3d/procedural/Geometry3D.hpp"
#include "haylen/3d/procedural/LSystem3D.hpp"
#include "haylen/3d/procedural/Metaballs3D.hpp"
#include "haylen/3d/procedural/SpaceColonization3D.hpp"
#include "haylen/3d/procedural/SurfaceExtraction3D.hpp"
#include "haylen/3d/procedural/SurfaceScatter3D.hpp"
#include "haylen/3d/procedural/TexturePattern3D.hpp"
#include "haylen/3d/procedural/TileGrid3D.hpp"
#include "haylen/3d/procedural/TreeMesher3D.hpp"
#include "haylen/3d/procedural/VoxelMesher3D.hpp"
#include "haylen/3d/procedural/VoxelVolume3D.hpp"
#include "haylen/3d/procedural/WaveFunctionCollapse3D.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Noise2D.hpp"
#include "haylen/math/PoissonDisk3D.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/WaveSpectrum3D.hpp"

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
        for (const spatial3d::Cell3D& chunk : volume.takeChanges()) {
            hash.mix(hashGeometry(VoxelMesher3D::build(volume.copySection(chunk), {.kinds = kinds})));
        }
        return hash.getValue();
    }

    // Carves a rough solid of the engine with twelve others, joins it with one and keeps what a last one shares with it.
    static std::uint64_t hashBooleans() {
        // clang-format off
        const auto solidOf = [](float radius, std::uint64_t seed) {
            DistanceField3D field({.width = 17, .height = 17, .depth = 17, .spacing = radius * 0.18F, .origin = {radius * -1.44F, radius * -1.44F, radius * -1.44F}, .band = radius});
            field.apply({.shape = {.kind = DistanceField3D::ShapeKind::Sphere, .radius = radius, .relief = DistanceField3D::Relief{.seed = seed, .frequency = 1.0F / radius, .amplitude = radius * 0.2F}}});
            return graphics3d::MeshData3D::fromGeometry(SurfaceExtraction3D::extract(field, {.method = SurfaceExtraction3D::Method::MarchingCubes}));
        };
        const auto placeOf = [](math::Vec3 position, float angle) {
            return math::Mat4::compose(position, math::Quat::fromAxisAngle({0.0F, 1.0F, 0.0F}, angle), {1.0F, 1.0F, 1.0F});
        };
        // clang-format on

        manifold::ManifoldBoolean3D boolean;
        graphics3d::MeshData3D rock = solidOf(2.0F, 3);
        const graphics3d::MeshData3D tool = solidOf(0.7F, 4);
        for (int dig = 0; dig < 12; ++dig) {
            const auto step = static_cast<float>(dig);
            rock = graphics3d::MeshBooleans3D::combine(rock, tool, {.operation = Boolean3DClient::Operation::Subtract, .transform = placeOf({2.0F - 0.33F * step, 0.2F * static_cast<float>(dig % 5), 1.3F - 0.21F * step}, step), .material = 1}, boolean.getClient());
        }
        rock = graphics3d::MeshBooleans3D::combine(rock, tool, {.transform = placeOf({0.0F, 2.0F, 0.0F}, 0.5F)}, boolean.getClient());
        rock = graphics3d::MeshBooleans3D::combine(rock, solidOf(2.2F, 5), {.operation = Boolean3DClient::Operation::Intersect, .transform = placeOf({0.4F, 0.3F, 0.0F}, 1.0F)}, boolean.getClient());

        core::Fnv1a<std::uint64_t> hash;
        for (std::size_t vertex = 0; vertex < rock.positions.size(); ++vertex) {
            mix(hash, rock.positions[vertex]);
            mix(hash, rock.normals[vertex]);
        }
        for (const std::uint32_t index : rock.indices) {
            hash.mix(std::uint64_t{index});
        }
        return hash.getValue();
    }

    // Balls on a spiral that leaves the box, every fourth of which carves the others.
    static std::uint64_t hashMetaballs() {
        std::vector<Metaballs3D::Ball> balls;
        for (int ball = 0; ball < 24; ++ball) {
            const auto step = static_cast<float>(ball);
            balls.push_back({.position = {0.09F * step - 1.0F, 0.31F * static_cast<float>(ball % 7) - 0.9F, 0.23F * static_cast<float>(ball % 11) - 1.1F}, .radius = 0.25F + 0.02F * static_cast<float>(ball % 5), .strength = ball % 4 == 3 ? -0.7F : 1.0F, .color = {0.04F * step, 0.5F, 1.0F - 0.04F * step, 1.0F}});
        }

        core::JobSystem jobs([](const std::string& error) { ADD_FAILURE() << error; });
        Metaballs3D metaballs({.box = {.min = {-1.3F, -1.3F, -1.3F}, .max = {1.3F, 1.3F, 1.3F}}, .spacing = 0.07F});
        Geometry3D geometry;
        metaballs.build(balls, jobs, geometry);
        return hashGeometry(geometry);
    }

    static std::uint64_t hashTexturePattern() {
        using Kind = TexturePattern3D::Kind;
        using Blend = TexturePattern3D::Blend;
        core::JobSystem jobs([](const std::string& error) { ADD_FAILURE() << error; });
        math::Random random(25);
        const TexturePattern3D flat = TexturePattern3D::paint({.width = 96, .height = 64, .layers = {{.kind = Kind::Ridged, .frequency = {6, 4, 1}, .warp = 0.4F}, {.kind = Kind::Edges, .frequency = {5, 3, 1}, .jitter = 0.8F, .amount = 0.6F, .blend = Blend::Multiply}, {.kind = Kind::Cells, .amount = 0.2F}}}, random, jobs);
        const TexturePattern3D volume = TexturePattern3D::paint({.width = 24, .height = 20, .depth = 16, .layers = {{.kind = Kind::Billow, .frequency = {2, 3, 4}}, {.kind = Kind::Distance, .amount = 0.5F, .blend = Blend::Maximum}}}, random, jobs);
        core::Fnv1a<std::uint64_t> hash;
        for (const TexturePattern3D* pattern : {&flat, &volume}) {
            for (const float value : pattern->getValues()) {
                mix(hash, value);
            }
        }
        const graphics::Image normals = flat.toNormalMap(0.1F);
        for (const std::uint8_t byte : normals.getPixels()) {
            hash.mix(std::uint64_t{byte});
        }
        return hash.getValue();
    }

    static std::uint64_t hashLSystem() {
        math::Random random(23);
        const TreeSkeleton3D bush = LSystem3D::grow({.axiom = "X", .rules = {{'X', "F[+XL]/[&XL]/FX", 2.0F}, {'X', "F[-XL]^FX", 1.0F}, {'F', "FF"}}, .rounds = 5, .step = 0.05F, .lengthScale = 0.9F, .angleVariation = 0.1F, .stepVariation = 0.2F, .bend = 0.3F}, random);
        return hashGeometry(TreeMesher3D::build(bush, {.sides = 7, .leaves = TreeMesher3D::Leaves{.cards = 2}}, random));
    }

    static std::uint64_t hashSpaceColonization() {
        math::Random random(24);
        const TreeSkeleton3D tree = SpaceColonization3D::grow({.shape = SpaceColonization3D::CrownShape::Cone, .lift = 0.2F}, random);
        return hashGeometry(TreeMesher3D::build(tree, {.minRadius = 0.012F, .leaves = TreeMesher3D::Leaves{}}, random));
    }

    // A district with a house on every lot, whose roofs and windows take turns.
    static std::uint64_t hashCity() {
        const std::vector<math::Vec2> outline{{-150.0F, -90.0F}, {120.0F, -130.0F}, {190.0F, 20.0F}, {60.0F, 140.0F}, {-140.0F, 100.0F}};
        math::Random random(26);
        const CityLayout3D city = CityLayout3D::plan({.outline = outline, .irregularity = 0.8F}, random);
        core::Fnv1a<std::uint64_t> hash;
        hash.mix(hashGeometry(city.buildGround({})));
        for (std::size_t lot = 0; lot < city.lots.size(); ++lot) {
            const auto shape = static_cast<BuildingMesher3D::RoofShape>(lot % 3);
            const std::vector<std::vector<math::Vec2>> plan{city.lots[lot].outline};
            hash.mix(hashGeometry(BuildingMesher3D::build(plan, {.floors = 1 + static_cast<int>(lot % 4), .windows = BuildingMesher3D::Windows{.spacing = 2.1F}, .roof = {.shape = shape}})));
        }
        return hash.getValue();
    }

    static std::uint64_t hashPoissonPoints() {
        math::Random random(18);
        core::Fnv1a<std::uint64_t> hash;
        for (const math::Vec3 point : math::PoissonDisk3D::sample({.volume = {.min = {-4.0F, 0.0F, -4.0F}, .max = {4.0F, 3.0F, 4.0F}}, .minimumDistance = 0.7F}, random)) {
            mix(hash, point);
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

    // The long waves of a sea and the height of the water that floats on them.
    static std::uint64_t hashSea() {
        const math::WaveSpectrum3D sea({.direction = {3.0F, 4.0F}, .windSpeed = 11.0F, .fetch = 60000.0F, .spread = 0.3F, .seed = 23});
        core::Fnv1a<std::uint64_t> hash;
        mix(hash, {sea.getHeight(), sea.getDetailHeight(), sea.getDetailWavelength()});
        for (const math::GerstnerWaves3D::Wave& wave : sea.getWaves().getWaves()) {
            mix(hash, {wave.direction.x, wave.direction.y, wave.wavelength});
            mix(hash, {wave.amplitude, wave.steepness, wave.phase});
        }
        for (int place = 0; place < 200; ++place) {
            const auto step = static_cast<float>(place);
            const math::GerstnerWaves3D::Sample sample = sea.getWaves().sample({step * 1.7F, step * -0.9F}, step * 0.25F);
            mix(hash, sample.height);
            mix(hash, sample.normal);
            mix(hash, sample.velocity);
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
        {"booleans", 8652213577118404526U, [] { return hashBooleans(); }},
        {"metaballs", 10856973190681683852U, [] { return hashMetaballs(); }},
        {"texturePattern", 17008054851416124618ULL, [] { return hashTexturePattern(); }},
        {"lSystem", 3189829021664779630U, [] { return hashLSystem(); }},
        {"spaceColonization", 12470117294879936619U, [] { return hashSpaceColonization(); }},
        {"city", 10121167589085609493ULL, [] { return hashCity(); }},
        {"poissonPoints", 14449569768481244521U, [] { return hashPoissonPoints(); }},
        {"scatter", 17758116603083315317U, [] { return hashScatter(); }},
        {"randomPlaces", 10640086064328489547U, [] { return hashRandomPlaces(); }},
        {"sea", 12250570714618268251U, [] { return hashSea(); }},
    };
    // clang-format on
    for (const Generator& generator : generators) {
        SCOPED_TRACE(generator.name);
        EXPECT_EQ(generator.generate(), generator.hash);
    }
}

} // namespace haylen::procedural3d
