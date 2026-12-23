#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/graphics/PointCloud3D.hpp"
#include "haylen/3d/graphics/PointCloudData3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/GltfFiles.hpp"

namespace haylen::graphics3d {

// Draws point clouds in a view from 5 meters in front of the plane of their points and sends rays at them, which meet only the points that draw.
class PointCloud3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(app.readShaders3D());
        camera.position = {0.0F, 0.0F, 5.0F};
        // clang-format off
        app.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this](core::Engine& engine) {
            if (beforeView) {
                beforeView();
            }

            engine.getService<Renderer3D>().render(world, camera);
        }));
        // clang-format on
    }

    // A square wall one meter wide and high from the zero of the world, with so many points along each side.
    [[nodiscard]] static std::shared_ptr<const PointCloudData3D> makeWall(int side) {
        PointCloudData3D::Points wall;
        const float gap = 1.0F / static_cast<float>(side);
        for (int row = 0; row < side; ++row) {
            for (int column = 0; column < side; ++column) {
                wall.points.push_back({static_cast<float>(column) * gap, static_cast<float>(row) * gap, 0.0F});
            }
        }

        return PointCloudData3D::create(wall);
    }

    std::shared_ptr<PointCloud3D> add(PointCloud3D::Options options) {
        std::shared_ptr<PointCloud3D> cloud = app.engine().getService<Graphics3DPlugin>().createPointCloud(std::move(options));
        world->addPart(cloud);
        return cloud;
    }

    [[nodiscard]] std::optional<RenderWorld3D::Hit> shoot(math::Vec3 at) const {
        return world->raycast(math::Ray3D{{at.x, at.y, 5.0F}, {0.0F, 0.0F, -1.0F}}, {});
    }

    [[nodiscard]] static std::map<std::string, std::string> makeFiles() {
        const std::vector<std::uint8_t> glb = test::GltfFiles::glb(test::GltfFiles::pointOctree());
        return {{"content/models/cloud.glb", std::string(glb.begin(), glb.end())}};
    }

    test::EngineFixture app{makeFiles()};

    // What the app does in a frame before its view, once the points have made room for others.
    std::function<void()> beforeView;
    Camera3D camera;
    std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
};

// A wall of ten thousand points draws where the app put them, moves with its transform and leaves the world without a trace.
TEST_F(PointCloud3DTest, MeetsRaysWhereItsPointsDraw) {
    const std::shared_ptr<PointCloud3D> cloud = add({.data = makeWall(100), .pixelSpacing = 0.01F, .draw = {.screenSize = false, .pickable = true}});
    app.frames(3);
    ASSERT_EQ(app.engine().getError(), nullptr) << app.engine().getError()->what();
    const std::optional<RenderWorld3D::Hit> hit = shoot({0.42F, 0.17F, 0.0F});
    ASSERT_TRUE(hit.has_value());
    EXPECT_EQ(world->findPart(hit->instance), cloud);
    EXPECT_LT((hit->point - math::Vec3{0.42F, 0.17F, 0.0F}).getLength(), 1e-4F);
    EXPECT_FALSE(shoot({-0.5F, 0.17F, 0.0F}).has_value());

    cloud->setTransform(math::Mat4::compose({-0.7F, 0.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
    app.frames(2);
    EXPECT_TRUE(shoot({-0.5F, 0.17F, 0.0F}).has_value());
    EXPECT_FALSE(shoot({0.42F, 0.17F, 0.0F}).has_value());

    world->removePart(*cloud);
    app.frames(1);
    EXPECT_EQ(world->size(), 0U);
}

// The points of a model that loads with the option `stream` come from its file once a view needs them, and the frames until then are incomplete, so no splash screen gives way to an empty cloud.
TEST_F(PointCloud3DTest, BringsThePointsOfAStreamedFileOnceAViewNeedsThem) {
    const Model3D model = app.engine().getAssets().load<Model3D>("model3d", "models/cloud.glb", core::Json{{"stream", true}});
    ASSERT_NE(model.getPointCloud(0), nullptr);
    EXPECT_EQ(model.getPointCloud(0)->getPointCount(), 3U);
    add({.data = model.getPointCloud(0), .draw = {.screenSize = false, .pickable = true}});
    EXPECT_FALSE(shoot({1.0F, 0.0F, 0.0F}).has_value());
    ASSERT_TRUE(app.frameUntil([this] { return app.engine().isFrameComplete(); }));
    app.frames(1);
    ASSERT_EQ(app.engine().getError(), nullptr) << app.engine().getError()->what();
    EXPECT_TRUE(shoot({1.0F, 0.0F, 0.0F}).has_value());
    EXPECT_TRUE(shoot({0.0F, 1.0F, 0.0F}).has_value());
}

// Between two frames a cloud may lose points that the last frame drew, to other data or to a smaller count of the app, and a ray then meets only those that are still there.
TEST_F(PointCloud3DTest, MeetsNoRayWithPointsThatLeft) {
    constexpr int kSide = 700;
    const PointCloud3D::Options wall{.data = makeWall(kSide), .pixelSpacing = 0.01F, .draw = {.screenSize = false, .pickable = true}};
    const std::shared_ptr<PointCloud3D> cloud = add(wall);
    app.frames(10);
    ASSERT_TRUE(shoot({0.5F, 0.5F, 0.0F}).has_value());

    // clang-format off
    std::size_t shots = 0;
    beforeView = [&] {
        for (int step = 0; step < kSide; ++step) {
            const float at = static_cast<float>(step) / static_cast<float>(kSide);
            const std::optional<RenderWorld3D::Hit> hit = shoot({at, at, 0.0F});
            ++shots;
            if (hit) {
                EXPECT_LT((hit->point - math::Vec3{at, at, 0.0F}).getLength(), 0.05F);
            }
        }
    };
    // clang-format on
    app.engine().getService<Graphics3DPlugin>().setMaxPoints(10000);
    app.frames(2);
    ASSERT_EQ(app.engine().getError(), nullptr) << app.engine().getError()->what();
    EXPECT_GT(shots, 0U);
    beforeView = nullptr;

    PointCloud3D::Options other = wall;
    other.data = makeWall(10);
    cloud->setOptions(other);
    EXPECT_FALSE(shoot({0.5F, 0.5F, 0.0F}).has_value());
    app.frames(2);
    EXPECT_TRUE(shoot({0.5F, 0.5F, 0.0F}).has_value());

    other.data = nullptr;
    cloud->setOptions(other);
    EXPECT_FALSE(shoot({0.5F, 0.5F, 0.0F}).has_value());
    app.frames(1);
    EXPECT_EQ(world->size(), 0U);
}

// A cloud that leaves while its points are on their way from the file leaves nothing in memory once they arrive.
TEST_F(PointCloud3DTest, LetsGoOfACloudThatLeavesWhileItsPointsLoad) {
    std::shared_ptr<PointCloud3D> cloud;
    std::weak_ptr<const PointCloudData3D> data;
    {
        const Model3D model = app.engine().getAssets().load<Model3D>("model3d", "models/cloud.glb", core::Json{{"stream", true}});
        cloud = add({.data = model.getPointCloud(0), .draw = {.screenSize = false}});
        data = model.getPointCloud(0);
    }

    app.frames(1);
    EXPECT_FALSE(app.engine().isFrameComplete());
    world->removePart(*cloud);
    cloud.reset();
    // clang-format off
    EXPECT_TRUE(app.frameUntil([this, &data] {
        static_cast<void>(app.engine().getAssets().releaseUnused());
        return data.expired();
    }));
    // clang-format on
}

TEST_F(PointCloud3DTest, RefusesWhatNothingCanDraw) {
    EXPECT_THROW(static_cast<void>(PointCloudData3D::create({})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(PointCloudData3D::create({.points = {{}, {}}, .normals = {{}}})), std::invalid_argument);
    EXPECT_THROW(add({.pixelSpacing = 0.0F}), std::invalid_argument);
    EXPECT_THROW(add({.size = -1.0F}), std::invalid_argument);
}

} // namespace haylen::graphics3d
