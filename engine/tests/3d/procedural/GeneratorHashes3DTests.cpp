#include <gtest/gtest.h>

#include <bit>
#include <cstdint>
#include <string_view>
#include <vector>

#include "haylen/3d/procedural/DistanceField3D.hpp"
#include "haylen/3d/procedural/Geometry3D.hpp"
#include "haylen/3d/procedural/SurfaceExtraction3D.hpp"
#include "haylen/core/Fnv1a.hpp"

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
};

TEST_F(GeneratorHashes3DTest, EveryGeneratorMakesTheSameContentOnEveryPlatform) {
    const std::vector<Generator> generators{
        {"marchingCubes", 10585232415504699783U, [] { return hashSurface(SurfaceExtraction3D::Method::MarchingCubes); }},
        {"surfaceNets", 9496058121857484503U, [] { return hashSurface(SurfaceExtraction3D::Method::SurfaceNets); }},
    };
    for (const Generator& generator : generators) {
        SCOPED_TRACE(generator.name);
        EXPECT_EQ(generator.generate(), generator.hash);
    }
}

} // namespace haylen::procedural3d
