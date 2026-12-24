#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <stdexcept>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/SplatData3D.hpp"
#include "haylen/3d/graphics/Splats3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// Takes clouds of gaussian splats to the GPU and draws them through the instances of a render world, which keep a cloud from shadows, outlines, batches and materials.
class Splats3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(fixture.readShaders3D());
        camera.position = {0.0F, 0.0F, 5.0F};
    }

    // Three splats of degree 0 on the axis that the camera looks along, red, green and blue, and one behind the camera.
    [[nodiscard]] static SplatData3D getData() {
        SplatData3D data;
        data.positions = {{0.0F, 0.0F, 0.0F}, {0.3F, 0.0F, -1.0F}, {-0.3F, 0.0F, -2.0F}, {0.0F, 0.0F, 9.0F}};
        data.rotations.assign(4, math::Quat::identity());
        data.scales.assign(4, {0.1F, 0.1F, 0.1F});
        data.opacities = {1.0F, 0.8F, 0.6F, 1.0F};
        data.harmonics = {{1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}, {0.0F, 0.0F, 1.0F}, {1.0F, 1.0F, 1.0F}};
        return data;
    }

    [[nodiscard]] Splats3D create(const SplatData3D& data) {
        return Splats3D::create(fixture.engine().getGraphics(), data);
    }

    void renderWorldEachFrame() {
        // clang-format off
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this](core::Engine& engine) {
            engine.getService<Renderer3D>().render(world, camera);
        }));
        // clang-format on
    }

    // A frame of the null device after the views of the world drew.
    [[nodiscard]] const gpu::NullDevice::FrameRecord& getLastFrame() {
        return dynamic_cast<const gpu::NullDevice&>(fixture.engine().getGraphics().getGpu()).getLastFrame();
    }

    // Adds an instance that draws the cloud.
    MeshInstance3D add(const Splats3D& splats) {
        const MeshInstance3D instance = world->add({.mesh = splats.getMesh(), .materials = {splats.getMaterial()}});
        world->setSplats(instance, splats);
        return instance;
    }

    test::EngineFixture fixture;
    Camera3D camera;
    std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
};

// A cloud keeps its count, its degree, its color space and the box of its splats out to three standard deviations, and an instance draws it without shadows.
TEST_F(Splats3DTest, DrawsACloudThroughAnInstance) {
    const Splats3D splats = create(getData());
    EXPECT_EQ(splats.size(), 4U);
    EXPECT_EQ(splats.getDegree(), 0);
    EXPECT_EQ(splats.getColorSpace(), SplatData3D::ColorSpace::Srgb);
    EXPECT_FLOAT_EQ(splats.getBounds().max.z, 9.3F);
    EXPECT_FLOAT_EQ(splats.getBounds().min.x, -0.6F);

    const MeshInstance3D instance = world->add({.mesh = splats.getMesh(), .materials = {splats.getMaterial()}});
    world->setSplats(instance, splats);
    world->setCastsShadows(instance, true);
    static_cast<void>(world->addLight({.direction = {0.3F, -1.0F, -0.2F}, .castsShadows = true}));
    renderWorldEachFrame();
    fixture.frames(2);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();

    EXPECT_EQ(world->getSplatsCount(), 1U);
    EXPECT_EQ(world->getInstances().castsShadows[0], 0U) << "A cloud casts no shadow whatever the instance asks.";
    ASSERT_TRUE(world->getSplats(instance).has_value());
    EXPECT_EQ(*world->getSplats(instance), splats);

    world->setMesh(instance, splats.getMesh());
    EXPECT_FALSE(world->getSplats(instance).has_value()) << "A mesh that the instance takes later ends the cloud.";
    EXPECT_EQ(world->getSplatsCount(), 0U);
}

// The clouds of one color space that no other surface parts blend in one layer, which covers the view in a pass of its own, and a cloud of the other color space takes a layer of its own.
TEST_F(Splats3DTest, BlendsTheCloudsOfAColorSpaceInOneLayer) {
    renderWorldEachFrame();
    fixture.frames(2);
    const std::size_t empty = getLastFrame().passes.size();

    static_cast<void>(add(create(getData())));
    fixture.frames(1);
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.engine().isFrameComplete(); })) << "The programs that order the cloud never compiled.";
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(getLastFrame().passes.size(), empty + 2) << "The cloud draws into its layer, and the layer covers the view.";

    static_cast<void>(add(create(getData())));
    fixture.frames(1);
    EXPECT_EQ(getLastFrame().passes.size(), empty + 2) << "Both clouds blend in one layer.";

    SplatData3D linear = getData();
    linear.colorSpace = SplatData3D::ColorSpace::Linear;
    static_cast<void>(add(create(linear)));
    fixture.frames(1);
    EXPECT_EQ(getLastFrame().passes.size(), empty + 4) << "The linear cloud blends in linear light.";
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// A cloud that grows from a scale of 0, along one axis or all of them, shows once its transform holds some space, and the frames before it draw the rest of the world.
TEST_F(Splats3DTest, DrawsAroundACloudThatIsSquashedFlat) {
    renderWorldEachFrame();
    const MeshInstance3D instance = add(create(getData()));
    for (const math::Vec3 scale : {math::Vec3{1.0F, 0.0F, 1.0F}, math::Vec3{}, math::Vec3{1.0F, 1.0F, 1.0F}}) {
        world->setTransform(instance, math::Mat4::compose({0.0F, 0.0F, -3.0F}, math::Quat::identity(), scale));
        fixture.frames(1);
        ASSERT_TRUE(fixture.frameUntil([this] { return fixture.engine().isFrameComplete(); }));
        ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    }
}

// A cloud orders its splats again only once the camera or its instance moves, with the compute programs of a device that has them, whose cloud keeps no centers on the CPU, and on the CPU elsewhere, whose order writes its image.
TEST(Splats3DDeviceTest, OrdersACloudOnlyWhenItsViewMoves) {
    for (const bool computes : {true, false}) {
        // clang-format off
        const auto makeDevice = [computes] {
            gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
            capabilities.compute = computes;
            return std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities);
        };
        // clang-format on
        test::EngineFixture fixture({}, nullptr, test::EngineFixture::Options{.gpuDevice = makeDevice});
        ASSERT_TRUE(fixture.readShaders3D());
        SplatData3D data;
        data.positions = {{0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, -1.0F}};
        data.rotations.assign(2, math::Quat::identity());
        data.scales.assign(2, {0.1F, 0.1F, 0.1F});
        data.opacities = {1.0F, 1.0F};
        data.harmonics = {{1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}};
        const Splats3D splats = Splats3D::create(fixture.engine().getGraphics(), data);
        EXPECT_EQ(splats.getCenters().size(), computes ? 0U : 2U);

        const std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
        const MeshInstance3D instance = world->add({.mesh = splats.getMesh(), .materials = {splats.getMaterial()}});
        world->setSplats(instance, splats);
        Camera3D camera;
        camera.position = {0.0F, 0.0F, 5.0F};
        // clang-format off
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&world, &camera](core::Engine& engine) {
            engine.getService<Renderer3D>().render(world, camera);
        }));
        // clang-format on
        // The first frames wait for the programs that order the cloud, which compile in the background.
        fixture.frames(1);
        ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.engine().isFrameComplete(); }));
        fixture.frames(1);
        ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
        const auto& device = dynamic_cast<const gpu::NullDevice&>(fixture.engine().getGraphics().getGpu());
        EXPECT_EQ(device.getLastFrame().dispatches, 0) << computes;
        EXPECT_EQ(device.getLastFrame().imageWrites, 0) << computes;

        camera.position = {0.0F, 0.0F, -5.0F};
        camera.rotation = math::Quat::fromAxisAngle({0.0F, 1.0F, 0.0F}, math::Math::kPi);
        fixture.frames(1);
        EXPECT_EQ(device.getLastFrame().dispatches > 0, computes);
        EXPECT_EQ(device.getLastFrame().imageWrites, computes ? 0 : 1);
        fixture.frames(1);
        EXPECT_EQ(device.getLastFrame().dispatches, 0) << computes;
        EXPECT_EQ(fixture.engine().getError(), nullptr) << computes;
    }
}

// An instance that draws a cloud takes no outline, no batch and no materials, and an instance with an outline or a batch takes no cloud.
TEST_F(Splats3DTest, KeepsACloudFromOutlinesBatchesAndMaterials) {
    const Splats3D splats = create(getData());
    const MeshInstance3D cloud = world->add({.mesh = splats.getMesh(), .materials = {splats.getMaterial()}});
    world->setSplats(cloud, splats);
    EXPECT_THROW(world->setOutline(cloud, RenderWorld3D::Outline{}), std::invalid_argument);
    EXPECT_THROW(world->setMaterials(cloud, {Material3D::create()}), std::invalid_argument);
    const std::array<math::Mat4, 2> copies{math::Mat4::identity(), math::Mat4::identity()};
    EXPECT_THROW(world->setBatch(cloud, copies), std::invalid_argument);

    const MeshInstance3D outlined = world->add({.mesh = splats.getMesh(), .materials = {splats.getMaterial()}});
    world->setOutline(outlined, RenderWorld3D::Outline{});
    EXPECT_THROW(world->setSplats(outlined, splats), std::invalid_argument);
    EXPECT_THROW(world->setSplats(outlined, Splats3D{}), std::invalid_argument);
}

// A cloud refuses data that draws nothing or holds values a gaussian cannot take, with the sentence of the first check it fails.
TEST_F(Splats3DTest, RefusesDataThatDrawsNoSplats) {
    EXPECT_THROW(static_cast<void>(create(SplatData3D{})), std::invalid_argument);

    SplatData3D uneven = getData();
    uneven.opacities.pop_back();
    EXPECT_THROW(static_cast<void>(create(uneven)), std::invalid_argument);
    SplatData3D shallow = getData();
    shallow.degree = 1;
    EXPECT_THROW(static_cast<void>(create(shallow)), std::invalid_argument);
    SplatData3D flat = getData();
    flat.rotations[1] = math::Quat{0.0F, 0.0F, 0.0F, 0.0F};
    EXPECT_THROW(static_cast<void>(create(flat)), std::invalid_argument);
    SplatData3D shrunk = getData();
    shrunk.scales[2].y = -0.1F;
    EXPECT_THROW(static_cast<void>(create(shrunk)), std::invalid_argument);
    SplatData3D bright = getData();
    bright.opacities[0] = 1.5F;
    EXPECT_THROW(static_cast<void>(create(bright)), std::invalid_argument);
}

} // namespace haylen::graphics3d
