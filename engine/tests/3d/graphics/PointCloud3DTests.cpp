#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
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
        app.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this](core::Engine& engine) { engine.getService<Renderer3D>().render(world, camera); }));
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
    Camera3D camera;
    std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
};

// A wall of ten thousand points draws where the app put them, moves with its transform and leaves the world without a trace.
TEST_F(PointCloud3DTest, MeetsRaysWhereItsPointsDraw) {
    PointCloudData3D::Points wall;
    for (int row = 0; row < 100; ++row) {
        for (int column = 0; column < 100; ++column) {
            wall.points.push_back({static_cast<float>(column) * 0.01F, static_cast<float>(row) * 0.01F, 0.0F});
        }
    }

    const std::shared_ptr<PointCloud3D> cloud = add({.data = PointCloudData3D::create(wall), .pixelSpacing = 0.01F, .draw = {.screenSize = false, .pickable = true}});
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

TEST_F(PointCloud3DTest, RefusesWhatNothingCanDraw) {
    EXPECT_THROW(static_cast<void>(PointCloudData3D::create({})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(PointCloudData3D::create({.points = {{}, {}}, .normals = {{}}})), std::invalid_argument);
    EXPECT_THROW(add({.pixelSpacing = 0.0F}), std::invalid_argument);
    EXPECT_THROW(add({.size = -1.0F}), std::invalid_argument);
}

} // namespace haylen::graphics3d
