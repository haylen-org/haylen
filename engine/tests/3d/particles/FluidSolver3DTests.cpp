#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "3d/particles/FluidSettings3D.hpp"
#include "3d/particles/FluidSolver3D.hpp"
#include "haylen/3d/particles/Fluid3D.hpp"
#include "haylen/3d/particles/PlacedDistanceField3D.hpp"
#include "haylen/3d/procedural/DistanceField3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::particles3d {

// The liquids that the CPU moves, by each of their methods: they keep their volume in their box and out of what stands in it.
class FluidSolver3DTest : public ::testing::TestWithParam<Fluid3D::Method> {
  protected:
    static constexpr float kSpacing = 0.1F;
    static constexpr math::Vec3 kSize{12.0F, 8.0F, 4.0F};

    void SetUp() override {
        settings.cells = {static_cast<int>(kSize.x), static_cast<int>(kSize.y), static_cast<int>(kSize.z)};
        settings.size = kSize;
        settings.spacing = kSpacing;
        settings.gravity = {0.0F, -9.81F / kSpacing, 0.0F};
        settings.seconds = Fluid3D::kStep;
        settings.viscosity = 0.02F;
        settings.maxSpeed = 20.0F / kSpacing;
        settings.iterations = 4;
    }

    // Fills the box from its smallest corner up to the end with particles at rest distance.
    void fill(math::Vec3 end) {
        std::vector<FluidSolver3D::Particle> particles;
        for (float z = FluidSettings3D::kRadius; z < end.z; z += FluidSettings3D::kRestDistance) {
            for (float y = FluidSettings3D::kRadius; y < end.y; y += FluidSettings3D::kRestDistance) {
                for (float x = FluidSettings3D::kRadius; x < end.x; x += FluidSettings3D::kRestDistance) {
                    particles.push_back({.place = {x, y, z}});
                }
            }
        }

        solver.add(particles);
    }

    void run(int steps) {
        for (int step = 0; step < steps; ++step) {
            if (GetParam() == Fluid3D::Method::Mpm) {
                solver.stepGrid(settings, jobs());
            } else {
                solver.stepParticles(settings, jobs());
            }
        }
    }

    [[nodiscard]] core::JobSystem& jobs() {
        return app.engine().getJobs();
    }

    test::EngineFixture app;
    FluidSettings3D settings;
    FluidSolver3D solver;
};

// A dam of a quarter of the width breaks, and the liquid comes to rest as a level pool of the same volume, whose surface lies between the liquid and the air.
TEST_P(FluidSolver3DTest, ComesToRestLevelWithItsWholeVolume) {
    fill({3.0F, 6.0F, kSize.z});
    run(420);

    float height = 0.0F;
    std::size_t right = 0;
    for (const FluidSolver3D::Particle& particle : solver.getParticles()) {
        const math::Vec3 inside = math::Vec3::max(math::Vec3::min(particle.place, kSize), {});
        ASSERT_TRUE(particle.place.isFinite() && particle.speed.isFinite());
        ASSERT_EQ(particle.place, inside);
        height += particle.place.y;
        right += particle.place.x > kSize.x * 0.5F ? 1U : 0U;
    }

    const auto count = static_cast<float>(solver.getParticles().size());
    EXPECT_NEAR(height / count, 0.75F, 0.15F);
    EXPECT_NEAR(static_cast<float>(right) / count, 0.5F, 0.06F);

    std::vector<float> samples;
    solver.sampleSurface(settings, 0.0F, jobs(), samples);
    const spatial3d::Cell3D counts = FluidSolver3D::countSamples(settings.cells);
    const auto sampleAt = [&samples, &counts](int x, int y, int z) { return samples[static_cast<std::size_t>((z * counts.y + y) * counts.x + x)]; };
    EXPECT_LT(sampleAt(13, 2, 5), 0.0F);
    EXPECT_GT(sampleAt(13, 7, 5), 0.0F);
}

// A ball that stands in the pool and a solid of distances beside it hold no particle, also of the liquid that starts in them.
TEST_P(FluidSolver3DTest, FlowsAroundBallsAndSolids) {
    constexpr float kRadius = 1.2F;
    constexpr math::Vec3 kBall{3.0F, 1.0F, 2.0F};
    constexpr math::Vec3 kSolid{9.0F, 1.0F, 2.0F};
    const auto solid = std::make_shared<procedural3d::DistanceField3D>(procedural3d::DistanceField3D::Options{.spacing = kSpacing / 8.0F, .origin = math::Vec3{-2.0F, -2.0F, -2.0F} * kSpacing, .band = kRadius * kSpacing});
    solid->apply({.shape = {.radius = kRadius * kSpacing}});
    const std::array<Fluid3D::Obstacle, 1> balls{{{.position = kBall, .radius = kRadius}}};
    fill({kSize.x, 2.0F, kSize.z});
    settings.obstacles = balls;
    settings.solid = {.field = solid, .position = kSolid * kSpacing};
    run(120);

    for (const FluidSolver3D::Particle& particle : solver.getParticles()) {
        ASSERT_GT(math::Vec3::distance(particle.place, kBall), kRadius - 0.05F);
        ASSERT_GT(math::Vec3::distance(particle.place, kSolid), kRadius - 0.1F);
    }
}

INSTANTIATE_TEST_SUITE_P(Methods, FluidSolver3DTest, ::testing::Values(Fluid3D::Method::Sph, Fluid3D::Method::Mpm), [](const ::testing::TestParamInfo<Fluid3D::Method>& tested) { return tested.param == Fluid3D::Method::Mpm ? std::string("Mpm") : std::string("Sph"); });

} // namespace haylen::particles3d
