#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Anchor3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/GuiAnchor.hpp"

namespace haylen::graphics3d {

// Places GUIs over points of a 3D world as a camera at 5 meters on the z axis sees them on a display of 1920 by 1080 units: the projection, points behind the camera, the scale by distance, the fade of the occlusion and the targets that come and go.
class Anchor3DTest : public ::testing::Test {
  protected:
    static constexpr math::Rect2D kDisplay{0.0F, 0.0F, 1920.0F, 1080.0F};
    static constexpr float kTolerance = 1e-3F;

    void SetUp() override {
        camera.position = {0.0F, 0.0F, 5.0F};
    }

    // The frame of the number, which lasts the seconds of a frame at 20 frames each second.
    [[nodiscard]] static ui::GuiAnchor::Frame frame(std::uint64_t number) {
        return {.display = kDisplay, .safe = kDisplay, .number = number, .seconds = 0.05F};
    }

    Camera3D camera;
};

TEST_F(Anchor3DTest, ProjectsItsPointThroughTheCameraOntoTheDisplay) {
    Anchor3D anchor(camera, math::Vec3{0.0F, 0.0F, 0.0F});
    const ui::GuiAnchor::Spot middle = anchor.locate(frame(1));
    EXPECT_TRUE(middle.visible);
    EXPECT_NEAR(middle.point.x, 960.0F, kTolerance);
    EXPECT_NEAR(middle.point.y, 540.0F, kTolerance);
    EXPECT_NEAR(middle.distance, 5.0F, kTolerance);
    EXPECT_EQ(middle.pivot, math::Vec2(0.5F, 1.0F));
    EXPECT_FLOAT_EQ(middle.opacity, 1.0F);

    // The offset moves the point in meters of the world, so a point above the target lands higher on the display.
    anchor.setOptions({.offset = {0.0F, 1.0F, 0.0F}});
    const ui::GuiAnchor::Spot raised = anchor.locate(frame(2));
    EXPECT_LT(raised.point.y, 540.0F);
    EXPECT_EQ(anchor.getWorldPoint(), math::Vec3(0.0F, 1.0F, 0.0F));
}

// A leader runs from the GUI to where the camera sees the target itself, below the offset that raises the GUI, while the target lies in front of the camera.
TEST_F(Anchor3DTest, DrawsALeaderToTheTargetBelowTheOffset) {
    Anchor3D anchor(camera, math::Vec3{0.0F, 0.0F, 0.0F}, {.offset = {0.0F, 1.0F, 0.0F}});
    EXPECT_FALSE(anchor.locate(frame(1)).leader.has_value());

    anchor.setOptions({.offset = {0.0F, 1.0F, 0.0F}, .leader = Anchor3D::LeaderStyle{.color = math::Color{1.0F, 0.5F, 0.0F, 1.0F}, .width = 2.0F}});
    const ui::GuiAnchor::Spot raised = anchor.locate(frame(2));
    ASSERT_TRUE(raised.leader.has_value());
    EXPECT_NEAR(raised.leader->point.x, 960.0F, kTolerance);
    EXPECT_NEAR(raised.leader->point.y, 540.0F, kTolerance);
    EXPECT_LT(raised.point.y, raised.leader->point.y);
    EXPECT_EQ(raised.leader->color, (math::Color{1.0F, 0.5F, 0.0F, 1.0F}));
    EXPECT_FLOAT_EQ(raised.leader->width, 2.0F);

    // A target behind the camera has no point on the display to lead to.
    anchor.setOptions({.leader = Anchor3D::LeaderStyle{}, .clampToScreen = true});
    anchor.setTarget(math::Vec3{0.0F, 0.0F, 10.0F});
    const ui::GuiAnchor::Spot behind = anchor.locate(frame(3));
    EXPECT_TRUE(behind.visible);
    EXPECT_FALSE(behind.leader.has_value());
}

// A point behind the camera shows only on a GUI that keeps to the screen, far past the edge of the side the camera would turn to.
TEST_F(Anchor3DTest, SendsAPointBehindTheCameraPastTheEdgeItWouldTurnTo) {
    Anchor3D anchor(camera, math::Vec3{0.0F, 0.0F, 10.0F});
    EXPECT_FALSE(anchor.locate(frame(1)).visible);

    anchor.setOptions({.clampToScreen = true});
    const ui::GuiAnchor::Spot behind = anchor.locate(frame(2));
    EXPECT_TRUE(behind.visible);
    EXPECT_TRUE(behind.clampToScreen);
    EXPECT_GT(behind.point.y, kDisplay.getBottom());

    anchor.setTarget(math::Vec3{3.0F, 0.0F, 10.0F});
    EXPECT_GT(anchor.locate(frame(3)).point.x, kDisplay.getRight());
    anchor.setTarget(math::Vec3{-3.0F, 0.0F, 10.0F});
    EXPECT_LT(anchor.locate(frame(4)).point.x, kDisplay.x);
}

TEST_F(Anchor3DTest, ScalesWithTheDistanceWithinItsLimits) {
    Anchor3D anchor(camera, math::Vec3{0.0F, 0.0F, 0.0F}, {.scaleDistance = 2.5F});
    EXPECT_NEAR(anchor.locate(frame(1)).scale, 0.5F, kTolerance);
    anchor.setOptions({.scaleDistance = 0.5F});
    EXPECT_NEAR(anchor.locate(frame(2)).scale, 0.25F, kTolerance);
    anchor.setOptions({.scaleDistance = 50.0F});
    EXPECT_NEAR(anchor.locate(frame(3)).scale, 1.0F, kTolerance);
    anchor.setOptions({});
    EXPECT_NEAR(anchor.locate(frame(4)).scale, 1.0F, kTolerance);
}

// The opacity follows the measured share over the fade time, once in each frame, and asks for frames while it moves.
TEST_F(Anchor3DTest, FadesTowardTheShareThatTheViewSees) {
    Anchor3D anchor(camera, math::Vec3{0.0F, 0.0F, 0.0F}, {.occlusion = Anchor3D::Occlusion::Fade, .fadeTime = 0.2F});
    EXPECT_FLOAT_EQ(anchor.locate(frame(1)).opacity, 1.0F);

    anchor.setVisibility(0.0F);
    const ui::GuiAnchor::Spot fading = anchor.locate(frame(2));
    EXPECT_NEAR(fading.opacity, 0.75F, kTolerance);
    EXPECT_TRUE(fading.moving);
    EXPECT_NEAR(anchor.locate(frame(2)).opacity, 0.75F, kTolerance);
    for (std::uint64_t number = 3; number <= 5; ++number) {
        static_cast<void>(anchor.locate(frame(number)));
    }

    const ui::GuiAnchor::Spot faded = anchor.locate(frame(6));
    EXPECT_FLOAT_EQ(faded.opacity, 0.0F);
    EXPECT_FALSE(faded.moving);

    // A share stops at the share itself, and a point outside the view shows whatever its share.
    anchor.setVisibility(0.5F);
    for (std::uint64_t number = 7; number <= 12; ++number) {
        static_cast<void>(anchor.locate(frame(number)));
    }
    EXPECT_NEAR(anchor.locate(frame(13)).opacity, 0.5F, kTolerance);
    anchor.setTarget(math::Vec3{100.0F, 0.0F, 0.0F});
    anchor.setOptions({.occlusion = Anchor3D::Occlusion::Fade, .fadeTime = 0.0F});
    EXPECT_FLOAT_EQ(anchor.locate(frame(14)).opacity, 1.0F);
}

// Hiding shows a GUI whole while at least half of the points around its anchor show and hides it otherwise, and no occlusion ignores the share.
TEST_F(Anchor3DTest, HidesOnceMoreThanHalfIsCovered) {
    Anchor3D anchor(camera, math::Vec3{0.0F, 0.0F, 0.0F}, {.occlusion = Anchor3D::Occlusion::Hide, .fadeTime = 0.0F});
    anchor.setVisibility(0.5F);
    EXPECT_FLOAT_EQ(anchor.locate(frame(1)).opacity, 1.0F);
    anchor.setVisibility(0.4F);
    EXPECT_FLOAT_EQ(anchor.locate(frame(2)).opacity, 0.0F);
    anchor.setOptions({.fadeTime = 0.0F});
    EXPECT_FLOAT_EQ(anchor.locate(frame(3)).opacity, 1.0F);
    EXPECT_THROW(anchor.setVisibility(1.5F), std::invalid_argument);
}

// A node and a mesh instance place the anchor at their origin in the world while they exist and show, and an anchor whose target is gone or hidden shows nothing.
TEST_F(Anchor3DTest, FollowsNodesAndMeshInstancesWhileTheyShow) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = nodes3d::NodeTree3D::create();
    nodes3d::Node3D parent = tree->add({.position = {1.0F, 0.0F, 0.0F}});
    nodes3d::Node3D child = tree->add(parent, {.position = {0.0F, 2.0F, 0.0F}});
    Anchor3D anchor(camera, child);
    EXPECT_EQ(anchor.getWorldPoint(), math::Vec3(1.0F, 2.0F, 0.0F));
    parent.setVisible(false);
    EXPECT_FALSE(anchor.getWorldPoint().has_value());
    EXPECT_FALSE(anchor.locate(frame(1)).visible);
    child.destroy();
    EXPECT_FALSE(anchor.locate(frame(2)).visible);

    core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    graphics::Device device{std::make_unique<gpu::NullDevice>(), jobs};
    MeshData3D data;
    data.positions = {{-1.0F, -1.0F, 0.0F}, {1.0F, -1.0F, 0.0F}, {0.0F, 1.0F, 0.0F}};
    data.indices = {0, 1, 2};
    const auto world = std::make_shared<RenderWorld3D>();
    const MeshInstance3D instance = world->add({.mesh = Mesh3D::create(device, data), .materials = {Material3D::create()}, .transform = math::Mat4::compose({0.0F, -1.0F, 0.0F}, math::Quat::identity(), {2.0F, 2.0F, 2.0F})});
    anchor.setTarget(Anchor3D::InstanceTarget{.world = world, .instance = instance});
    EXPECT_EQ(anchor.getWorldPoint(), math::Vec3(0.0F, -1.0F, 0.0F));
    EXPECT_TRUE(anchor.locate(frame(3)).visible);
    world->remove(instance);
    EXPECT_FALSE(anchor.locate(frame(4)).visible);
}

TEST_F(Anchor3DTest, RefusesOptionsAndPointsItCannotUse) {
    EXPECT_THROW(static_cast<void>(Anchor3D(camera, math::Vec3{0.0F, std::numeric_limits<float>::infinity(), 0.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Anchor3D(camera, math::Vec3{}, {.scaleDistance = -1.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Anchor3D(camera, math::Vec3{}, {.minScale = 2.0F, .maxScale = 1.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Anchor3D(camera, math::Vec3{}, {.minScale = 0.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Anchor3D(camera, math::Vec3{}, {.fadeTime = -0.1F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Anchor3D(camera, math::Vec3{}, {.occlusionRadius = std::numeric_limits<float>::quiet_NaN()})), std::invalid_argument);
    Anchor3D anchor(camera, math::Vec3{});
    EXPECT_THROW(anchor.setOptions({.pivot = {std::numeric_limits<float>::infinity(), 0.0F}}), std::invalid_argument);
    EXPECT_THROW(anchor.setOptions({.leader = Anchor3D::LeaderStyle{.width = 0.0F}}), std::invalid_argument);
    EXPECT_THROW(anchor.setTarget(math::Vec3{std::numeric_limits<float>::quiet_NaN(), 0.0F, 0.0F}), std::invalid_argument);
}

} // namespace haylen::graphics3d
