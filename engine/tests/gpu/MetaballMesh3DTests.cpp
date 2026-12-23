#include <gtest/gtest.h>

#include <vector>

#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/ImageComparison.hpp"
#include "gpu/support/Renderer3DFixture.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/MetaballMesh3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/procedural/Metaballs3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Image.hpp"

namespace haylen::graphics3d {

// The surface of metaballs that compute programs build and draw by the count that they wrote, which looks like the one of the task pool.
class GpuMetaballMesh3DTest : public test::Renderer3DFixture {
  protected:
    using Balls = std::vector<procedural3d::Metaballs3D::Ball>;

    static constexpr int kSide = 256;

    // The normals and the colors of both surfaces come from sums of floats that a GPU and a CPU round apart, and a pixel of the outline may fall on either side of an edge.
    static constexpr int kTolerance = 3;
    static constexpr int kEdgePixels = 32;
};

TEST_P(GpuMetaballMesh3DTest, LooksLikeTheSurfaceOfTheTaskPool) {
    core::Engine& engine = fixture->engine();
    // clang-format off
    const auto make = [&engine](bool compute) {
        return MetaballMesh3D(engine.getGraphics(), engine.getFrameComposer(), engine.getJobs(), engine.getService<Graphics3DPlugin>().getShaders(), {.surface = {.spacing = 0.13F}, .compute = compute});
    };
    // clang-format on
    MetaballMesh3D computed = make(true);
    MetaballMesh3D built = make(false);
    if (!computed.isComputed()) {
        GTEST_SKIP() << "This device runs no compute programs that bind six storage buffers.";
    }

    useSize(kSide);
    camera.position = {0.0F, 0.0F, 6.0F};
    lighting3d::Light3D light;
    light.direction = {-0.4F, -0.7F, -0.6F};
    static_cast<void>(world->addLight(light));
    MeshInstance3D shown = world->add({.mesh = built.getMesh(), .materials = {Material3D::create({.roughness = 0.6F})}});

    // The second surface lies in other cells and holds fewer triangles, so nothing of the first one stays.
    const std::vector<Balls> steps{
        {{.position = {-0.6F, 0.1F, 0.0F}, .radius = 0.7F, .color = {.r = 1.0F, .g = 0.2F, .b = 0.1F, .a = 1.0F}}, {.position = {0.5F, 0.0F, 0.3F}, .color = {.r = 0.1F, .g = 0.8F, .b = 0.3F, .a = 1.0F}}, {.position = {-0.6F, 0.9F, 0.0F}, .strength = -1.0F}, {.position = {1.6F, -1.0F, 0.0F}}},
        {{.position = {0.9F, -0.8F, -1.1F}, .radius = 0.4F}},
    };
    for (const Balls& balls : steps) {
        built.update(balls);
        world->setMesh(shown, built.getMesh());
        const graphics::Image expected = readScene(2);

        // clang-format off
        ASSERT_TRUE(fixture->frameUntil([&] {
            computed.update(balls);
            return !computed.getMesh().getDrawRange();
        })) << "The compute programs never compiled.";
        // clang-format on
        world->setMesh(shown, computed.getMesh());
        const test::ImageComparison::Result result = test::ImageComparison::compare(readScene(2), expected, kTolerance);
        EXPECT_LE(result.differing, kEdgePixels) << result.largest;
        EXPECT_GT(test::ImageComparison::compare(expected, graphics::Image(kSide, kSide, math::Color::black()), kTolerance).differing, 500) << "The surface never showed.";
    }
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuMetaballMesh3DTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuMetaballMesh3DTest);

} // namespace haylen::graphics3d
