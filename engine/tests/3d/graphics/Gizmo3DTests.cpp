#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Gizmo3D.hpp"
#include "haylen/3d/graphics/OrbitControl3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/ViewGizmo3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::graphics3d {

// Draws a transform gizmo into a render world and the view gizmo over a corner, as a camera 5 meters along `z` sees them on a display of 800 by 600 units.
class Gizmo3DTest : public ::testing::Test {
  protected:
    static constexpr math::Rect2D kDisplay{0.0F, 0.0F, 800.0F, 600.0F};

    void SetUp() override {
        camera.position = {0.0F, 0.0F, 5.0F};
    }

    core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    graphics::Device device{std::make_unique<gpu::NullDevice>(), jobs};
    Camera3D camera;
};

// Each piece draws twice, among the surfaces and faded in the overlay queue, on the layers of the gizmo, without shadows and out of reach of the raycasts of the world.
TEST_F(Gizmo3DTest, PlacesEachPieceTwiceOutOfReachOfRaycasts) {
    Gizmo3D gizmo(device, {});
    const auto world = std::make_shared<RenderWorld3D>();
    gizmo.setWorld(world);
    gizmo.setLayers(4U);
    gizmo.draw(camera, kDisplay);

    const std::size_t pieces = gizmo.getGizmo().getPieces().size();
    ASSERT_GT(pieces, 0U);
    EXPECT_EQ(world->size(), pieces * 2U);
    const RenderWorld3D::Instances instances = world->getInstances();
    for (std::size_t index = 0; index < instances.layers.size(); ++index) {
        EXPECT_EQ(instances.layers[index], 4U);
        EXPECT_EQ(instances.castsShadows[index], 0U);
    }

    const math::Ray3D through{.origin = camera.position, .direction = {0.0F, 0.0F, -1.0F}};
    EXPECT_FALSE(world->raycast(through, {}).has_value());

    const std::span<const math::Color> tints = instances.tints;
    EXPECT_NEAR(tints[1].a, tints[0].a * Gizmo3D::kHiddenOpacity, 1.0e-5F);
}

// A hidden gizmo hides its instances, a world that changes takes them out of the world before, and a frame that draws what the frame before drew allocates nothing.
TEST_F(Gizmo3DTest, HidesMovesBetweenWorldsAndAllocatesNothingForAStillFrame) {
    Gizmo3D gizmo(device, {});
    const auto first = std::make_shared<RenderWorld3D>();
    gizmo.setWorld(first);
    gizmo.draw(camera, kDisplay);
    gizmo.draw(camera, kDisplay);
    {
        const test::AllocationTracker tracker;
        gizmo.draw(camera, kDisplay);
        EXPECT_EQ(tracker.getTotal(), 0U);
    }

    gizmo.setVisible(false);
    for (const std::uint8_t visible : first->getInstances().visible) {
        EXPECT_EQ(visible, 0U);
    }

    const auto second = std::make_shared<RenderWorld3D>();
    gizmo.setVisible(true);
    gizmo.setWorld(second);
    gizmo.draw(camera, kDisplay);
    EXPECT_EQ(first->size(), 0U);
    EXPECT_GT(second->size(), 0U);
}

// The gizmo follows the input of a frame through the camera: a press on the arrow of `x` and a drag to the right move the target along `x`.
TEST_F(Gizmo3DTest, FollowsTheInputThroughTheCamera) {
    Gizmo3D gizmo(device, {});
    gizmo.setWorld(std::make_shared<RenderWorld3D>());
    const graphics::GizmoView view = Gizmo3D::getView(camera, kDisplay);
    const float size = gizmo.getGizmo().getContext(view).size;
    const std::optional<math::Vec2> grab = view.project({0.6F * size, 0.0F, 0.0F});
    ASSERT_TRUE(grab.has_value());

    gizmo.update(camera, kDisplay, {.pointer = *grab, .down = true}, 1.0F / 60.0F);
    EXPECT_TRUE(gizmo.update(camera, kDisplay, {.pointer = *grab + math::Vec2{40.0F, 0.0F}, .down = true}, 1.0F / 60.0F));
    gizmo.update(camera, kDisplay, {.pointer = *grab + math::Vec2{40.0F, 0.0F}, .down = false}, 1.0F / 60.0F);
    EXPECT_GT(gizmo.getGizmo().getTransform().position.x, 0.0F);
    EXPECT_FALSE(gizmo.getGizmo().isDragging());
}

// The balls of the view gizmo lie in the corner of the view from the farthest to the nearest, and a tap names the axis of the nearest ball under it.
TEST_F(Gizmo3DTest, ShowsTheAxesInACornerAndPicksTheNearestBall) {
    ViewGizmo3D axes(device, {.corner = ViewGizmo3D::Corner::TopRight, .size = 100.0F, .margin = 10.0F});
    const std::span<const ViewGizmo3D::Axis> shown = axes.getAxes(camera, kDisplay);
    ASSERT_EQ(shown.size(), 6U);
    EXPECT_EQ(shown.back().label, "z");
    EXPECT_EQ(shown.front().label, "-z");
    for (const ViewGizmo3D::Axis& axis : shown) {
        EXPECT_GE(axis.point.x, 690.0F);
        EXPECT_LE(axis.point.x, 790.0F);
        EXPECT_GE(axis.point.y, 10.0F);
        EXPECT_LE(axis.point.y, 110.0F);
    }

    EXPECT_EQ(axes.pick(camera, kDisplay, {740.0F, 60.0F}, false), (math::Vec3{0.0F, 0.0F, 1.0F}));
    const auto right = std::ranges::find(shown, std::string_view{"x"}, &ViewGizmo3D::Axis::label);
    ASSERT_NE(right, shown.end());
    EXPECT_EQ(axes.pick(camera, kDisplay, right->point, false), (math::Vec3{1.0F, 0.0F, 0.0F}));
    EXPECT_FALSE(axes.pick(camera, kDisplay, {400.0F, 300.0F}, true).has_value());
    EXPECT_THROW(ViewGizmo3D(device, {.size = 0.0F}), std::invalid_argument);
}

// An orbit eases to the side of its target that a direction points to, within its pitch limits.
TEST_F(Gizmo3DTest, TurnsAnOrbitToLookFromAnAxis) {
    OrbitControl3D orbit({.distance = 5.0F, .smoothing = 0.0F});
    orbit.attach(camera);
    orbit.lookFrom({1.0F, 0.0F, 0.0F});
    orbit.update(camera, {}, 1.0F / 60.0F);
    EXPECT_NEAR(camera.getForward().x, -1.0F, 1.0e-4F);
    EXPECT_NEAR(camera.position.x, 5.0F, 1.0e-3F);

    orbit.lookFrom({0.0F, 1.0F, 0.0F});
    orbit.update(camera, {}, 1.0F / 60.0F);
    EXPECT_NEAR(camera.getForward().y, -std::sin(1.5F), 1.0e-4F);
    EXPECT_THROW(orbit.lookFrom({}), std::invalid_argument);
}

} // namespace haylen::graphics3d
