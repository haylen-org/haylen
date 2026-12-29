#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <vector>

#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/LoggedErrors.hpp"
#include "gpu/support/Renderer3DFixture.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Capabilities3D.hpp"
#include "haylen/3d/graphics/Degradation3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/Quality3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/lighting/LightProbeGrid3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/FailingSource.hpp"

namespace haylen::graphics3d {

// Lights closed rooms with the grids of light probes that follow their world, on the device of each graphics API, and reads the light that their surfaces show.
class GpuLightProbeGrid3DTest : public test::Renderer3DFixture {
  protected:
    // A view that the scene draws in every frame.
    struct View {
        std::shared_ptr<RenderWorld3D> world;
        Camera3D camera;
        graphics::RenderTarget target;
    };

    void SetUp() override {
        Renderer3DFixture::SetUp();
        if (IsSkipped() || HasFatalFailure()) {
            return;
        }

        for (const Capabilities3D::Feature& feature : getRenderer().getCapabilities().features) {
            if (feature.kind == Degradation3D::Kind::LightProbeGridRays && feature.support.state != ViewEffect3D::Support::State::Supported) {
                GTEST_SKIP() << feature.support.reason;
            }
        }

        useLight();
        camera.position = {};
        // clang-format off
        fixture->engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this](core::Engine& drawing) {
            for (const View& view : views) {
                drawing.getFrameComposer().beginCapture(view.target);
                drawing.getService<Renderer3D>().render(view.world, view.camera);
                drawing.getFrameComposer().endCapture();
            }
        }));
        // clang-format on
    }

    // The scene lives as long as the engine, so the views leave their worlds before it goes.
    void TearDown() override {
        views.clear();
        Renderer3DFixture::TearDown();
    }

    [[nodiscard]] Renderer3D& getRenderer() {
        return fixture->engine().getService<Renderer3D>();
    }

    // A surface that scatters its light evenly and mirrors none.
    [[nodiscard]] static Material3D makeMatte(math::Color albedo, math::Color glow = math::Color::black()) {
        return Material3D::create({.baseColor = math::Color::fromLinear(albedo), .roughness = 1.0F, .emissiveColor = math::Color::fromLinear(glow), .specular = 0.0F});
    }

    void addBox(RenderWorld3D& into, math::Vec3 size, math::Vec3 position, const Material3D& material, bool inward = false) {
        static_cast<void>(into.add({.mesh = Mesh3D::create(fixture->engine().getGraphics(), Primitives3D::box({.size = size, .inward = inward})), .materials = {material}, .transform = placedAt(position)}));
    }

    // The frames within which every grid of the tests rests. A pass of their rays fits a frame, and a grid rests after at most 448 passes, 400 that spread the light and 48 that average it.
    static constexpr int kMostFrames = 500;

    // Plays frames until the grids of every view rest and every surface draws. The light shows only once its programs compiled, which has a wait of its own, so the one for the light to settle says nothing of the compiler, and it counts frames, so a grid that never stops sending rays fails it on every machine and a slow machine does not.
    void rest() {
        fixture->frames(2);
        // clang-format off
        EXPECT_TRUE(fixture->frameUntil([this] { return !getRenderer().isAwaitingProbes() && fixture->engine().isFrameComplete(); }, test::EngineFixture::kCompileTimeout)) << "The light of the grids never showed.";
        EXPECT_TRUE(fixture->frameWithin(kMostFrames, [this] { return !getRenderer().isCapturingProbes() && fixture->engine().isFrameComplete(); })) << "The grids never came to rest within " << kMostFrames << " frames.";
        // clang-format on
        fixture->frames(2);
        EXPECT_EQ(getRenderer().getStats().lightProbeRays, 0U);
    }

    // The mean light of a square of 16 pixels of the view, by its column and row of four.
    [[nodiscard]] static math::Vec3 getMean(const graphics::Device::TargetLight& light, int column, int row) {
        constexpr int kSide = 16;
        math::Vec3 sum;
        for (int y = row * kSide; y < (row + 1) * kSide; ++y) {
            for (int x = column * kSide; x < (column + 1) * kSide; ++x) {
                const std::size_t first = (static_cast<std::size_t>(y) * static_cast<std::size_t>(light.width) + static_cast<std::size_t>(x)) * 4;
                sum = sum + math::Vec3{light.values.at(first), light.values.at(first + 1), light.values.at(first + 2)};
            }
        }

        return sum * (1.0F / static_cast<float>(kSide * kSide));
    }

    [[nodiscard]] static math::Vec3 getMean(const graphics::Device::TargetLight& light) {
        math::Vec3 sum;
        for (int block = 0; block < 16; ++block) {
            sum = sum + getMean(light, block % 4, block / 4);
        }

        return sum * (1.0F / 16.0F);
    }

    static void expectNear(math::Vec3 value, math::Vec3 expected, float share) {
        EXPECT_NEAR(value.x, expected.x, expected.x * share);
        EXPECT_NEAR(value.y, expected.y, expected.y * share);
        EXPECT_NEAR(value.z, expected.z, expected.z * share);
    }

    std::vector<View> views;
};

// Every point of a closed room whose walls glow evenly holds the light of the walls and of all its reflections, in the color of the walls. A white room, whose light would grow without an end, settles at ten times its glow, since a reflection keeps nine tenths at most. The room then holds still to the bit.
TEST_P(GpuLightProbeGrid3DTest, SumsTheReflectionsInAClosedRoom) {
    constexpr float kGlow = 0.2F;
    struct Room {
        math::Color albedo;
        math::Vec3 light;
    };

    for (const Room& room : {Room{{0.8F, 0.4F, 0.1F, 1.0F}, {5.0F, 1.0F / 0.6F, 1.0F / 0.9F}}, Room{{1.0F, 1.0F, 1.0F, 1.0F}, {11.0F, 11.0F, 11.0F}}}) {
        SCOPED_TRACE(room.albedo.r);
        world = std::make_shared<RenderWorld3D>();
        addBox(*world, {4.0F, 4.0F, 4.0F}, {}, makeMatte(room.albedo, {kGlow, kGlow, kGlow, 1.0F}), true);
        static_cast<void>(world->addLightProbeGrid({.size = {3.6F, 3.6F, 3.6F}, .counts = {4, 4, 4}, .blendDistance = 100.0F, .update = lighting3d::LightProbeGrid3D::Update::Live}));
        views = {{.world = world, .camera = camera, .target = target}};
        rest();

        const graphics::Device::TargetLight light = readTargetLight();
        expectNear(getMean(light), room.light * kGlow, 0.04F);
        EXPECT_EQ(readTargetLight().values, light.values);
    }
}

// The wall between two rooms keeps the light of one out of the other, though the probes on both sides of it stand around the surfaces of the dark one.
TEST_P(GpuLightProbeGrid3DTest, KeepsTheLightOfARoomBehindItsWalls) {
    const Material3D matte = makeMatte({0.5F, 0.5F, 0.5F, 1.0F});
    addBox(*world, {6.0F, 3.0F, 3.0F}, {}, matte, true);
    addBox(*world, {0.1F, 3.0F, 3.0F}, {}, matte);
    addBox(*world, {0.1F, 2.8F, 2.8F}, {-2.9F, 0.0F, 0.0F}, makeMatte({0.5F, 0.5F, 0.5F, 1.0F}, {4.0F, 4.0F, 4.0F, 1.0F}));
    static_cast<void>(world->addLightProbeGrid({.size = {5.6F, 2.6F, 2.6F}, .counts = {8, 4, 4}, .update = lighting3d::LightProbeGrid3D::Update::Live}));

    // Each view stands at the far end of its room and looks at the wall between them.
    View lit{.world = world, .camera = camera, .target = target};
    lit.camera.position = {-2.6F, 0.0F, 0.0F};
    lit.camera.rotation = math::Quat::lookRotation({1.0F, 0.0F, 0.0F}, math::Vec3::up());
    views = {lit};
    rest();
    const float bright = getMean(readTargetLight()).x;
    ASSERT_GT(bright, 0.1F);

    views.front().camera.position = {2.6F, 0.0F, 0.0F};
    views.front().camera.rotation = math::Quat::lookRotation({-1.0F, 0.0F, 0.0F}, math::Vec3::up());
    rest();
    const graphics::Device::TargetLight dark = readTargetLight();
    for (int block = 0; block < 16; ++block) {
        EXPECT_LT(getMean(dark, block % 4, block / 4).x, bright * 0.02F) << block % 4 << ", " << block / 4;
    }
}

// A room whose lamp goes out is dark within half a second, however still its light stood before.
TEST_P(GpuLightProbeGrid3DTest, DarkensARoomWhoseLampGoesOut) {
    constexpr int kFrames = 30;
    addBox(*world, {4.0F, 4.0F, 4.0F}, {}, makeMatte({0.5F, 0.5F, 0.5F, 1.0F}), true);
    lighting3d::Light3D lamp{.type = lighting3d::Light3D::Type::Point, .intensity = 5.0F, .position = {0.0F, 1.0F, 0.0F}};
    const LightInstance3D lit = world->addLight(lamp);
    static_cast<void>(world->addLightProbeGrid({.size = {3.6F, 3.6F, 3.6F}, .counts = {4, 4, 4}, .update = lighting3d::LightProbeGrid3D::Update::Live}));
    views = {{.world = world, .camera = camera, .target = target}};
    rest();
    const float bright = getMean(readTargetLight()).x;
    ASSERT_GT(bright, 0.05F);

    lamp.intensity = 0.0F;
    world->setLight(lit, lamp);
    fixture->frames(kFrames);
    EXPECT_LT(getMean(readTargetLight()).x, bright * 0.01F);
}

// A grid that moves by a cell of its probes or turns where it stands shows every surface the light of its place, not the light that its probes held elsewhere.
TEST_P(GpuLightProbeGrid3DTest, KeepsTheLightOfEachPlaceWhenItsGridMoves) {
    addBox(*world, {8.0F, 4.0F, 4.0F}, {1.4F, 0.0F, 0.0F}, makeMatte({0.5F, 0.5F, 0.5F, 1.0F}), true);
    addBox(*world, {0.1F, 3.9F, 3.9F}, {-2.55F, 0.0F, 0.0F}, makeMatte({0.5F, 0.5F, 0.5F, 1.0F}, {4.0F, 2.0F, 1.0F, 1.0F}));
    const lighting3d::LightProbeGrid3D start{.position = {-0.6F, 0.0F, 0.0F}, .size = {3.6F, 3.6F, 3.6F}, .counts = {4, 4, 4}, .update = lighting3d::LightProbeGrid3D::Update::Live};
    const LightProbeGridInstance3D held = world->addLightProbeGrid(start);
    views = {{.world = world, .camera = camera, .target = target}};
    lighting3d::LightProbeGrid3D shifted = start;
    shifted.position.x += 1.2F;
    lighting3d::LightProbeGrid3D turned = start;
    turned.rotation = math::Quat::fromAxisAngle(math::Vec3::up(), math::Math::kPi * 0.5F);
    for (const lighting3d::LightProbeGrid3D& moved : {shifted, turned}) {
        SCOPED_TRACE(moved.position.x);
        world->setLightProbeGrid(held, start);
        rest();
        const graphics::Device::TargetLight before = readTargetLight();
        ASSERT_GT(getMean(before, 0, 1).x, getMean(before, 3, 1).x * 1.5F);

        world->setLightProbeGrid(held, moved);
        fixture->frames(2);
        const graphics::Device::TargetLight after = readTargetLight();
        for (int block = 0; block < 16; ++block) {
            SCOPED_TRACE(block);
            expectNear(getMean(after, block % 4, block / 4), getMean(before, block % 4, block / 4), 0.08F);
        }
    }
}

// Two grids turn in one frame that fails, and the one of the higher priority takes every ray of it, so the frame planned nothing for the other one but to turn its light. In a room that glows evenly the light of its probes suits every place, so the surfaces keep it, where a turn that got lost would leave the probes without any.
TEST_P(GpuLightProbeGrid3DTest, KeepsTheLightOfAGridWhoseTurnFailedWithItsFrame) {
    lighting3d::LightProbeGrid3D grid{.size = {3.6F, 3.6F, 3.6F}, .counts = {4, 4, 4}, .blendDistance = 100.0F, .update = lighting3d::LightProbeGrid3D::Update::Live};
    const Material3D wall = makeMatte({0.5F, 0.5F, 0.5F, 1.0F}, {0.2F, 0.2F, 0.2F, 1.0F});
    const auto other = std::make_shared<RenderWorld3D>();
    addBox(*world, {4.0F, 4.0F, 4.0F}, {}, wall, true);
    addBox(*other, {4.0F, 4.0F, 4.0F}, {}, wall, true);
    const LightProbeGridInstance3D held = world->addLightProbeGrid(grid);
    const LightProbeGridInstance3D first = other->addLightProbeGrid(grid);
    const graphics::RenderTarget shown = target;
    useLight();
    views = {{.world = world, .camera = camera, .target = shown}, {.world = other, .camera = camera, .target = target}};
    target = shown;
    rest();
    const graphics::Device::TargetLight before = readTargetLight();
    ASSERT_GT(getMean(before).x, 0.1F);

    const Quality3D quality = getRenderer().getQuality();
    Quality3D fewest = quality;
    fewest.lightProbes.raysPerFrame = Quality3D::LightProbes::kMinRays;
    getRenderer().setQuality(fewest);
    fixture->frames(2);
    grid.rotation = math::Quat::fromAxisAngle(math::Vec3::up(), math::Math::kPi * 0.5F);
    world->setLightProbeGrid(held, grid);
    grid.priority = 1;
    other->setLightProbeGrid(first, grid);

    test::FailingSource source;
    fixture->engine().getFrameComposer().addSource(source);
    source.failing = test::FailingSource::Step::Upload;
    fixture->frames(1);
    fixture->engine().getFrameComposer().removeSource(source);
    ASSERT_TRUE(fixture->engine().clearError());
    ASSERT_TRUE(errors->take("The renderer failed."));

    fixture->frames(1);
    expectNear(getMean(readTargetLight()), getMean(before), 0.04F);
    getRenderer().setQuality(quality);
    rest();
    expectNear(getMean(readTargetLight()), getMean(before), 0.04F);
}

// A grid of two levels walks along a wall that a panel lights from the side, so the small level leaves one end of the view, where the wide one lights the wall, and comes to the other. The wall keeps its light the whole way, and at the end it holds the light that the grid settles at there.
TEST_P(GpuLightProbeGrid3DTest, KeepsTheLightOfAWallWhileItsLevelsPassOverIt) {
    addBox(*world, {8.0F, 4.0F, 4.0F}, {1.4F, 0.0F, 0.0F}, makeMatte({0.5F, 0.5F, 0.5F, 1.0F}), true);
    addBox(*world, {0.1F, 3.9F, 3.9F}, {-2.55F, 0.0F, 0.0F}, makeMatte({0.5F, 0.5F, 0.5F, 1.0F}, {4.0F, 2.0F, 1.0F, 1.0F}));
    lighting3d::LightProbeGrid3D grid{.position = {-1.1F, 0.0F, -0.8F}, .size = {4.0F, 4.0F, 4.0F}, .counts = {8, 8, 8}, .levels = 2, .update = lighting3d::LightProbeGrid3D::Update::Live, .raysPerProbe = 32};
    const LightProbeGridInstance3D held = world->addLightProbeGrid(grid);
    views = {{.world = world, .camera = camera, .target = target}};
    rest();
    const graphics::Device::TargetLight before = readTargetLight();
    ASSERT_GT(getMean(before, 0, 1).x, getMean(before, 3, 1).x * 1.5F);

    constexpr int kSteps = 7;
    for (int step = 0; step < kSteps; ++step) {
        SCOPED_TRACE(step);
        grid.position.x += 0.4F;
        world->setLightProbeGrid(held, grid);
        fixture->frames(2);
        const graphics::Device::TargetLight walking = readTargetLight();
        for (int block = 0; block < 16; ++block) {
            SCOPED_TRACE(block);
            expectNear(getMean(walking, block % 4, block / 4), getMean(before, block % 4, block / 4), 0.2F);
        }
    }

    const graphics::Device::TargetLight arrived = readTargetLight();
    rest();
    const graphics::Device::TargetLight settled = readTargetLight();
    for (int block = 0; block < 16; ++block) {
        SCOPED_TRACE(block);
        expectNear(getMean(arrived, block % 4, block / 4), getMean(settled, block % 4, block / 4), 0.1F);
    }
}

// Two worlds light their own views in one frame. The room of the second one is the first one seen in a mirror, with a grid that lies turned in it, so its view is the mirror image of the other, and a world whose origin moves keeps its light where it was.
TEST_P(GpuLightProbeGrid3DTest, LightsWorldsOfTheirOwnWhereverTheirOriginsAndGridsStand) {
    const Material3D wall = makeMatte({0.5F, 0.5F, 0.5F, 1.0F});
    const Material3D red = makeMatte({0.5F, 0.5F, 0.5F, 1.0F}, {2.0F, 0.2F, 0.1F, 1.0F});
    lighting3d::LightProbeGrid3D grid{.size = {3.6F, 3.6F, 3.6F}, .counts = {4, 4, 4}, .update = lighting3d::LightProbeGrid3D::Update::Live};
    const auto mirrored = std::make_shared<RenderWorld3D>();
    addBox(*world, {4.0F, 4.0F, 4.0F}, {}, wall, true);
    addBox(*world, {0.1F, 3.0F, 3.0F}, {-1.95F, 0.0F, 0.0F}, red);
    static_cast<void>(world->addLightProbeGrid(grid));
    addBox(*mirrored, {4.0F, 4.0F, 4.0F}, {}, wall, true);
    addBox(*mirrored, {0.1F, 3.0F, 3.0F}, {1.95F, 0.0F, 0.0F}, red);
    grid.rotation = math::Quat::fromAxisAngle(math::Vec3::up(), math::Math::kPi * 0.5F);
    static_cast<void>(mirrored->addLightProbeGrid(grid));

    camera.position = {0.0F, 0.0F, 1.8F};
    const graphics::RenderTarget first = target;
    useLight();
    const graphics::RenderTarget second = target;
    views = {{.world = world, .camera = camera, .target = first}, {.world = mirrored, .camera = camera, .target = second}};
    rest();
    const graphics::Device::TargetLight reflection = readTargetLight();
    target = first;
    const graphics::Device::TargetLight light = readTargetLight();
    for (int block = 0; block < 16; ++block) {
        SCOPED_TRACE(block);
        expectNear(getMean(reflection, 3 - block % 4, block / 4), getMean(light, block % 4, block / 4), 0.05F);
    }

    // The new origin stands outside the room.
    world->setOrigin({0.0, 0.0, 50.0});
    views.front().camera.position.z -= 50.0F;
    fixture->frames(2);
    const graphics::Device::TargetLight moved = readTargetLight();
    for (int block = 0; block < 16; ++block) {
        SCOPED_TRACE(block);
        expectNear(getMean(moved, block % 4, block / 4), getMean(light, block % 4, block / 4), 0.05F);
    }
}

// A panel glows in one room, and a wall of the next room that no straight line joins to it takes its light around the corner through the volume of voxels: in one view through the rays of the effect, and in another one that names no effect through the wide level of a grid, whose rays go through the same volume. Both views show about the same light, and none of it stays once the panel left.
TEST_P(GpuLightProbeGrid3DTest, BringsTheLightOfAPanelAroundACornerThroughTheVoxels) {
    // The effect gathers its light in the frames in which the grid comes to rest too.
    constexpr int kSettledFrames = 32;
    addBox(*world, {8.0F, 4.0F, 4.0F}, {}, makeMatte({0.7F, 0.7F, 0.7F, 1.0F}), true);
    addBox(*world, {0.6F, 4.0F, 2.6F}, {0.0F, 0.0F, -0.7F}, makeMatte({0.7F, 0.7F, 0.7F, 1.0F}));
    const Mesh3D shape = Mesh3D::create(fixture->engine().getGraphics(), Primitives3D::box({.size = {0.1F, 3.0F, 3.0F}}));
    const MeshInstance3D panel = world->add({.mesh = shape, .materials = {makeMatte({0.5F, 0.5F, 0.5F, 1.0F}, {8.0F, 8.0F, 8.0F, 1.0F})}, .transform = placedAt({-3.85F, 0.0F, 0.0F})});
    static_cast<void>(world->addLightProbeGrid({.position = {2.0F, 0.0F, 0.0F}, .size = {3.6F, 3.6F, 3.6F}, .counts = {4, 4, 4}, .levels = 2, .update = lighting3d::LightProbeGrid3D::Update::Live, .raysPerProbe = 32}));

    camera.position = {2.4F, 0.0F, 0.5F};
    const graphics::RenderTarget first = target;
    useLight();
    const graphics::RenderTarget second = target;
    views = {{.world = world, .camera = camera, .target = first}, {.world = world, .camera = camera, .target = second}};
    views.front().camera.effects = {"voxelGlobalIllumination"};
    rest();
    fixture->frames(kSettledFrames);
    const float probes = getMean(readTargetLight()).x;
    target = first;
    const float effect = getMean(readTargetLight()).x;
    EXPECT_GT(effect, 0.02F);
    EXPECT_GT(probes, effect * 0.5F);
    EXPECT_LT(probes, effect * 2.0F);

    world->remove(panel);
    rest();
    fixture->frames(kSettledFrames);
    EXPECT_LT(getMean(readTargetLight()).x, effect * 0.02F);
    target = second;
    EXPECT_LT(getMean(readTargetLight()).x, probes * 0.02F);
}

// A closed wall thinner than a voxel parts a room with a panel that glows from a room without a light, and the volume of voxels keeps the second one dark.
TEST_P(GpuLightProbeGrid3DTest, KeepsTheRoomBehindAThinWallDarkInTheVoxels) {
    const Material3D matte = makeMatte({0.7F, 0.7F, 0.7F, 1.0F});
    addBox(*world, {8.0F, 4.0F, 4.0F}, {}, matte, true);
    addBox(*world, {0.05F, 4.0F, 4.0F}, {}, matte);
    addBox(*world, {0.1F, 3.0F, 3.0F}, {-3.85F, 0.0F, 0.0F}, makeMatte({0.5F, 0.5F, 0.5F, 1.0F}, {8.0F, 8.0F, 8.0F, 1.0F}));

    camera.effects = {"voxelGlobalIllumination"};
    camera.position = {-2.4F, 0.0F, 0.5F};
    const graphics::RenderTarget lit = target;
    views = {{.world = world, .camera = camera, .target = lit}};
    useLight();
    camera.position = {2.4F, 0.0F, 0.5F};
    views.push_back({.world = world, .camera = camera, .target = target});
    rest();
    fixture->frames(128);
    const float dark = getMean(readTargetLight()).x;
    target = lit;
    const float bright = getMean(readTargetLight()).x;
    EXPECT_GT(bright, 0.2F);
    EXPECT_LT(dark, bright * 0.02F);
}

// A lamp of one layer gives a room of another layer no light through the volume of voxels, and fills it with light once the room joins its layer.
TEST_P(GpuLightProbeGrid3DTest, LightsInTheVoxelsOnlyTheLayersOfALamp) {
    const Mesh3D walls = Mesh3D::create(fixture->engine().getGraphics(), Primitives3D::box({.size = {4.0F, 4.0F, 4.0F}, .inward = true}));
    const MeshInstance3D room = world->add({.mesh = walls, .materials = {makeMatte({0.7F, 0.7F, 0.7F, 1.0F})}, .layers = 1});
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Point, .intensity = 5.0F, .layers = 2, .position = {0.0F, 1.0F, 0.0F}}));
    camera.effects = {"voxelGlobalIllumination"};
    views = {{.world = world, .camera = camera, .target = target}};
    rest();
    fixture->frames(128);
    EXPECT_NEAR(getMean(readTargetLight()).x, 0.0F, 1e-3F);

    world->setLayers(room, 3);
    rest();
    fixture->frames(128);
    EXPECT_GT(getMean(readTargetLight()).x, 0.05F);
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuLightProbeGrid3DTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuLightProbeGrid3DTest);

} // namespace haylen::graphics3d
