#include <gtest/gtest.h>

#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/PointData3D.hpp"
#include "haylen/3d/graphics/Points3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// Shows points in a render world and sends rays at them.
class Points3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] std::shared_ptr<Points3D> add(Points3D::Options options) {
        std::shared_ptr<Points3D> points = app.engine().getService<Graphics3DPlugin>().createPoints(std::move(options));
        world.addPart(points);
        world.prepareParts();
        return points;
    }

    // A ray from 5 meters in front of the plane of the points straight at a place of it.
    [[nodiscard]] static math::Ray3D aim(float x) {
        return {{x, 0.0F, 5.0F}, {0.0F, 0.0F, -1.0F}};
    }

    test::EngineFixture app;
    RenderWorld3D world;
};

// A ray meets each point within half of its own size as the person sees it and within the threshold past it, and tells which point it met.
TEST_F(Points3DTest, MeetsRaysWithinTheSizeOfEachPoint) {
    const PointData3D data{.points = {{0.0F, 0.0F, 0.0F}, {5.0F, 0.0F, 0.0F}}, .sizes = {2.0F, 10.0F}};
    const std::shared_ptr<Points3D> points = add({.data = std::make_shared<const PointData3D>(data), .draw = {.pickable = true}});

    // From 10 meters, a view of 100 points and a right angle shows a point of the screen as 0.2 meters.
    Camera3D camera;
    camera.position = {0.0F, 0.0F, 10.0F};
    camera.fieldOfView = math::Math::kPi * 0.5F;
    const RenderWorld3D::RaycastOptions seen{.camera = &camera, .viewSize = {100.0F, 100.0F}};
    RenderWorld3D::RaycastOptions finger = seen;
    finger.screenThreshold = 2.0F;
    EXPECT_TRUE(world.raycast(aim(-0.19F), seen).has_value());
    EXPECT_FALSE(world.raycast(aim(-0.21F), seen).has_value());
    EXPECT_TRUE(world.raycast(aim(-0.59F), finger).has_value());
    EXPECT_FALSE(world.raycast(aim(-0.61F), finger).has_value());

    const std::optional<RenderWorld3D::Hit> second = world.raycast(aim(5.9F), seen);
    ASSERT_TRUE(second.has_value());
    EXPECT_EQ(world.findPart(second->instance), points);
    EXPECT_EQ(second->triangle, 1U);
    EXPECT_TRUE(math::Vec3::approximately(second->point, {5.0F, 0.0F, 0.0F}));
}

TEST_F(Points3DTest, RefusesPointsThatNothingCanDraw) {
    const std::shared_ptr<Points3D> points = add({});
    EXPECT_EQ(world.size(), 0U);
    EXPECT_THROW(points->setData({.points = {{}}, .sizes = {-1.0F}}), std::invalid_argument);
    EXPECT_THROW(points->setData({.points = {{}}, .rotations = {0.0F, 1.0F}}), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(app.engine().getService<Graphics3DPlugin>().createPoints({.size = -1.0F})), std::invalid_argument);
}

} // namespace haylen::graphics3d
