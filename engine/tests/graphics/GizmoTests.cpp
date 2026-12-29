#include <gtest/gtest.h>

#include <cmath>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string_view>

#include "haylen/graphics/Gizmo.hpp"
#include "haylen/graphics/GizmoDrag.hpp"
#include "haylen/graphics/GizmoPointHandle.hpp"
#include "haylen/graphics/GizmoView.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics {

// Drags the handles of a gizmo at the origin through views of a camera in perspective over an area of 800 by 600 units, with points of the area as the mouse and a finger give them and with rays of the world as a controller gives them.
class GizmoTest : public ::testing::Test {
  protected:
    static constexpr math::Rect2D kArea{0.0F, 0.0F, 800.0F, 600.0F};
    static constexpr math::Vec3 kX{1.0F, 0.0F, 0.0F};
    static constexpr math::Vec3 kY{0.0F, 1.0F, 0.0F};
    static constexpr math::Vec3 kZ{0.0F, 0.0F, 1.0F};

    // The view of an eye that looks at the origin, with the depth that a gizmo takes, from 0 at the near plane to 1 at the far plane.
    [[nodiscard]] static GizmoView view(math::Vec3 eye, const math::Rect2D& area = kArea) {
        const math::Mat4 projection = math::Mat4::perspective({.fieldOfView = math::Math::kPi / 3.0F, .aspect = area.width / area.height, .nearPlane = 0.1F, .farPlane = 100.0F, .reversedDepth = false});
        return {projection * math::Mat4::lookAt(eye, {}), area};
    }

    [[nodiscard]] static math::Vec2 at(const GizmoView& seen, math::Vec3 point) {
        const std::optional<math::Vec2> placed = seen.project(point);
        EXPECT_TRUE(placed.has_value());
        return placed.value_or(math::Vec2{});
    }

    // The world length of the size of the gizmo at its position.
    [[nodiscard]] static float size(const Gizmo& gizmo, const GizmoView& seen) {
        return gizmo.getContext(seen).size;
    }

    [[nodiscard]] static std::string_view held(const Gizmo& gizmo) {
        return gizmo.getHeld() != nullptr ? gizmo.getHeld()->getName() : std::string_view{};
    }

    [[nodiscard]] static float opacity(const Gizmo& gizmo, const GizmoView& seen, std::string_view name) {
        for (const std::shared_ptr<GizmoHandle>& handle : gizmo.getHandles()) {
            if (handle->getName() == name) {
                return handle->getOpacity(gizmo.getContext(seen));
            }
        }

        ADD_FAILURE() << "No handle is named " << name << ".";
        return 0.0F;
    }

    // Presses a point, drags in eight steps to another and lets go, and returns the name of the handle that the press took.
    static std::string_view slide(Gizmo& gizmo, const GizmoView& seen, math::Vec2 from, math::Vec2 to) {
        if (!gizmo.press(seen, from, false)) {
            return {};
        }

        const std::string_view name = held(gizmo);
        for (int step = 1; step <= 8; ++step) {
            gizmo.drag(seen, from + (to - from) * (static_cast<float>(step) / 8.0F));
        }

        gizmo.release();
        return name;
    }

    // The angle of a turn around an axis that a rotation makes, positive by the rule of the right hand.
    [[nodiscard]] static float angleAround(const math::Quat& rotation, math::Vec3 axis) {
        const float along = rotation.x * axis.x + rotation.y * axis.y + rotation.z * axis.z;
        return 2.0F * std::atan2(along, rotation.w);
    }

    // The point of the ring of the radius around `z` at an angle in degrees from `x`, as the view shows it.
    [[nodiscard]] static math::Vec2 ringPoint(const GizmoView& seen, float radius, float degrees) {
        const float turn = degrees * math::Math::kPi / 180.0F;
        return at(seen, (kX * std::cos(turn) + kY * std::sin(turn)) * radius);
    }

    // The foot of a point on the line of the screen through two points.
    [[nodiscard]] static math::Vec2 foot(math::Vec2 point, math::Vec2 from, math::Vec2 to) {
        const math::Vec2 along = (to - from).getNormalized();
        return from + along * math::Vec2::dot(point - from, along);
    }
};

// An arrow moves the target along its axis alone, and the arrow follows the finger along the line it shows on the screen.
TEST_F(GizmoTest, MovesAlongAnAxisAlone) {
    Gizmo gizmo({});
    const GizmoView seen = view({3.0F, 2.0F, 6.0F});
    const float length = size(gizmo, seen);
    const math::Vec2 grab = at(seen, kX * (0.6F * length));
    const math::Vec2 pointer = grab + math::Vec2{60.0F, 10.0F};
    EXPECT_EQ(slide(gizmo, seen, grab, pointer), "moveX");

    const math::Vec3 position = gizmo.getTransform().position;
    EXPECT_GT(position.x, 0.0F);
    EXPECT_NEAR(position.y, 0.0F, 1.0e-6F);
    EXPECT_NEAR(position.z, 0.0F, 1.0e-6F);

    const math::Vec2 moved = at(seen, position + kX * (0.6F * length));
    EXPECT_LT(math::Vec2::distance(moved, foot(pointer, at(seen, {}), grab)), 3.0F);
}

// A camera low over the ground sees the plane of `x` and `z` from its edge and the axis `z` from its end, which hide and leave reach, while the arrow along `x` still follows the finger without running away.
TEST_F(GizmoTest, HidesWhatTheViewSeesFromItsEdgeAndKeepsAGrazingDragBounded) {
    Gizmo gizmo({});
    const GizmoView seen = view({0.0F, 0.15F, 6.0F});
    const float length = size(gizmo, seen);
    EXPECT_EQ(opacity(gizmo, seen, "moveZX"), 0.0F);
    EXPECT_EQ(opacity(gizmo, seen, "moveZ"), 0.0F);
    EXPECT_GT(opacity(gizmo, seen, "moveX"), 0.0F);

    const GizmoHandle* plane = gizmo.hit(seen, at(seen, (kX + kZ) * (0.32F * length)), false);
    EXPECT_TRUE(plane == nullptr || plane->getName() != "moveZX");

    const math::Vec2 grab = at(seen, kX * (0.6F * length));
    EXPECT_EQ(slide(gizmo, seen, grab, grab + math::Vec2{50.0F, 0.0F}), "moveX");
    const math::Vec3 position = gizmo.getTransform().position;
    EXPECT_GT(position.x, 0.0F);
    EXPECT_LT(position.x, length);
    EXPECT_LT(math::Vec2::distance(at(seen, position + kX * (0.6F * length)), grab + math::Vec2{50.0F, 0.0F}), 3.0F);
}

// The square of a plane moves the target on its plane, under the finger.
TEST_F(GizmoTest, MovesOnAPlaneUnderTheFinger) {
    Gizmo gizmo({});
    const GizmoView seen = view({1.0F, 1.0F, 6.0F});
    const float length = size(gizmo, seen);
    const math::Vec3 middle = (kX + kY) * (0.32F * length);
    const math::Vec2 grab = at(seen, middle);
    const math::Vec2 pointer = grab + math::Vec2{30.0F, -20.0F};
    EXPECT_EQ(slide(gizmo, seen, grab, pointer), "moveXY");

    const math::Vec3 position = gizmo.getTransform().position;
    EXPECT_NEAR(position.z, 0.0F, 1.0e-5F);
    EXPECT_LT(math::Vec2::distance(at(seen, position + middle), pointer), 0.5F);
}

// The ring that faces the eye turns by the angle that the finger makes around its center, a quarter turn for a quarter of a circle, counter-clockwise around the axis that points at the eye.
TEST_F(GizmoTest, TurnsByTheAngleAroundTheCenter) {
    Gizmo gizmo({.mode = GizmoMode::Rotate});
    const GizmoView seen = view({0.0F, 0.0F, 6.0F});
    const float radius = 0.8F * size(gizmo, seen);
    ASSERT_TRUE(gizmo.press(seen, ringPoint(seen, radius, 45.0F), false));
    EXPECT_EQ(held(gizmo), "rotateZ");
    for (int step = 1; step <= 9; ++step) {
        gizmo.drag(seen, ringPoint(seen, radius, 45.0F + 10.0F * static_cast<float>(step)));
    }
    gizmo.release();

    EXPECT_NEAR(angleAround(gizmo.getTransform().rotation, kZ), math::Math::kHalfPi, 1.0e-3F);
}

// A ring seen from its edge turns by the travel of the finger along the ring, so the point under the finger follows it.
TEST_F(GizmoTest, TurnsARingSeenFromItsEdgeByTheTravelAlongIt) {
    Gizmo gizmo({.mode = GizmoMode::Rotate});
    const GizmoView seen = view({6.0F, 0.0F, 0.0F});
    const float radius = 0.8F * size(gizmo, seen);
    const float turn = math::Math::kPi / 6.0F;
    const math::Vec2 grab = at(seen, (kX * std::cos(turn) + kY * std::sin(turn)) * radius);
    EXPECT_EQ(slide(gizmo, seen, grab, grab + math::Vec2{0.0F, -20.0F}), "rotateZ");

    const float travel = 20.0F * seen.getUnitLength({});
    const float angle = angleAround(gizmo.getTransform().rotation, kZ);
    EXPECT_GT(angle, 0.0F);
    EXPECT_NEAR(angle, travel * std::cos(turn) / radius, 0.25F * travel / radius);
}

// The handle of an axis doubles the scale along it when the finger drags it its length again, and the cube of the center scales every axis by the travel of the finger to the right and up.
TEST_F(GizmoTest, ScalesAlongAnAxisAndEveryAxis) {
    Gizmo gizmo({.mode = GizmoMode::Scale});
    const GizmoView seen = view({3.0F, 2.0F, 6.0F});
    const float length = size(gizmo, seen);
    EXPECT_EQ(slide(gizmo, seen, at(seen, kX * (0.85F * length)), at(seen, kX * (1.7F * length))), "scaleX");
    EXPECT_NEAR(gizmo.getTransform().scale.x, 2.0F, 1.0e-3F);
    EXPECT_EQ(gizmo.getTransform().scale.y, 1.0F);

    gizmo.setTransform({});
    const math::Vec2 center = at(seen, {});
    EXPECT_EQ(slide(gizmo, seen, center, center + math::Vec2{30.0F, -30.0F}), "scaleUniform");
    const math::Vec3 scale = gizmo.getTransform().scale;
    EXPECT_NEAR(scale.x, 1.6F, 0.02F);
    EXPECT_EQ(scale.x, scale.y);
    EXPECT_EQ(scale.y, scale.z);

    // A target that is mirrored along `x` grows and stays mirrored.
    gizmo.setTransform({.scale = {-1.0F, 1.0F, 1.0F}});
    EXPECT_EQ(slide(gizmo, seen, center, center + math::Vec2{30.0F, -30.0F}), "scaleUniform");
    EXPECT_NEAR(gizmo.getTransform().scale.x, -1.6F, 0.02F);
    EXPECT_NEAR(gizmo.getTransform().scale.y, 1.6F, 0.02F);
}

// Moves snap the coordinates to the grid, turns snap to the step of the angle, and the held key snaps a gizmo that does not.
TEST_F(GizmoTest, SnapsMovesAndTurnsAndTheHeldKeyTurnsSnappingOn) {
    Gizmo gizmo({.snap = {.move = 0.5F, .rotate = math::Math::kPi / 12.0F, .scale = 0.0F}, .snapping = true});
    const GizmoView seen = view({0.0F, 0.0F, 6.0F});
    const float length = size(gizmo, seen);
    EXPECT_EQ(slide(gizmo, seen, at(seen, kX * (0.6F * length)), at(seen, kX * (0.6F * length + 1.3F))), "moveX");
    EXPECT_NEAR(gizmo.getTransform().position.x, 1.5F, 1.0e-5F);

    gizmo.setTransform({});
    gizmo.setMode(GizmoMode::Rotate);
    const float radius = 0.8F * length;
    EXPECT_EQ(slide(gizmo, seen, ringPoint(seen, radius, 45.0F), ringPoint(seen, radius, 95.0F)), "rotateZ");
    EXPECT_NEAR(angleAround(gizmo.getTransform().rotation, kZ), math::Math::kPi / 4.0F, 1.0e-4F);

    Gizmo plain({.snap = {.move = 0.5F, .rotate = 0.0F, .scale = 0.0F}});
    const math::Vec2 grab = at(seen, kX * (0.6F * length));
    plain.update(seen, {.pointer = grab, .down = true, .snap = true}, 0.0F);
    plain.update(seen, {.pointer = at(seen, kX * (0.6F * length + 0.7F)), .down = true, .snap = true}, 0.0F);
    plain.update(seen, {.pointer = at(seen, kX * (0.6F * length + 0.7F)), .down = false, .snap = true}, 0.0F);
    EXPECT_NEAR(plain.getTransform().position.x, 0.5F, 1.0e-5F);
}

// Scales snap to the step of the scale on the axes that the handle scales, the cube snaps every axis, the held key turns the snapping off on a gizmo that snaps, and a scale never snaps down to nothing.
TEST_F(GizmoTest, SnapsScalesAndTheHeldKeyTurnsSnappingOff) {
    Gizmo gizmo({.mode = GizmoMode::Scale, .snap = {.move = 0.0F, .rotate = 0.0F, .scale = 0.25F}, .snapping = true});
    const GizmoView seen = view({3.0F, 2.0F, 6.0F});
    const float length = size(gizmo, seen);
    const math::Vec2 grab = at(seen, kX * (0.85F * length));
    const math::Vec2 reach = at(seen, kX * (1.55F * length));
    EXPECT_EQ(slide(gizmo, seen, grab, reach), "scaleX");
    EXPECT_NEAR(gizmo.getTransform().scale.x, 1.75F, 1.0e-5F);
    EXPECT_EQ(gizmo.getTransform().scale.y, 1.0F);

    gizmo.setTransform({});
    const math::Vec2 center = at(seen, {});
    EXPECT_EQ(slide(gizmo, seen, center, center + math::Vec2{30.0F, -30.0F}), "scaleUniform");
    const math::Vec3 scale = gizmo.getTransform().scale;
    EXPECT_NEAR(scale.x, 1.5F, 1.0e-5F);
    EXPECT_EQ(scale.x, scale.y);
    EXPECT_EQ(scale.y, scale.z);

    gizmo.setTransform({.position = {}, .rotation = math::Quat::identity(), .scale = {0.1F, 0.1F, 0.1F}});
    EXPECT_EQ(slide(gizmo, seen, center, center + math::Vec2{-60.0F, 60.0F}), "scaleUniform");
    EXPECT_GT(gizmo.getTransform().scale.x, 0.0F);
    EXPECT_LT(gizmo.getTransform().scale.x, 0.01F);

    gizmo.setTransform({});
    gizmo.update(seen, {.pointer = grab, .down = true, .snap = true}, 0.0F);
    gizmo.update(seen, {.pointer = reach, .down = true, .snap = true}, 0.0F);
    gizmo.update(seen, {.pointer = reach, .down = false, .snap = true}, 0.0F);
    EXPECT_NEAR(gizmo.getTransform().scale.x, 1.0F + 0.7F / 0.85F, 1.0e-3F);
}

// In local space the axes turn with the target, so the arrow of `x` of a target turned a quarter around `y` moves it along `-z` of the world.
TEST_F(GizmoTest, MovesAlongTheAxesOfTheTargetInLocalSpace) {
    Gizmo gizmo({.space = Gizmo::Space::Local});
    gizmo.setTransform({.position = {}, .rotation = math::Quat::fromAxisAngle(kY, math::Math::kHalfPi), .scale = {1.0F, 1.0F, 1.0F}});
    const GizmoView seen = view({6.0F, 3.0F, 2.0F});
    const float length = size(gizmo, seen);
    const math::Vec3 axis = gizmo.getTransform().rotation.rotate(kX);
    EXPECT_EQ(slide(gizmo, seen, at(seen, axis * (0.6F * length)), at(seen, axis * (0.6F * length + 1.0F))), "moveX");

    const math::Vec3 position = gizmo.getTransform().position;
    EXPECT_NEAR(position.x, 0.0F, 1.0e-5F);
    EXPECT_NEAR(position.y, 0.0F, 1.0e-5F);
    EXPECT_NEAR(position.z, -1.0F, 1.0e-3F);
}

// The center moves the target on the plane that faces the eye, and with snapping on it steps along the axes of a turned target as the arrows do.
TEST_F(GizmoTest, SnapsTheMoveOfTheCenterAlongTheAxesOfTheTargetInLocalSpace) {
    Gizmo gizmo({.space = Gizmo::Space::Local, .snap = {.move = 0.5F, .rotate = 0.0F, .scale = 0.0F}, .snapping = true});
    gizmo.setTransform({.position = {}, .rotation = math::Quat::fromAxisAngle(kZ, math::Math::kPi / 4.0F), .scale = {1.0F, 1.0F, 1.0F}});
    const GizmoView seen = view({0.0F, 0.0F, 6.0F});
    const math::Vec3 first = gizmo.getTransform().rotation.rotate(kX);
    const math::Vec3 second = gizmo.getTransform().rotation.rotate(kY);
    EXPECT_EQ(slide(gizmo, seen, at(seen, {}), at(seen, first * 1.1F + second * 0.4F)), "moveView");

    const math::Vec3 position = gizmo.getTransform().position;
    EXPECT_NEAR(math::Vec3::dot(position, first), 1.0F, 1.0e-4F);
    EXPECT_NEAR(math::Vec3::dot(position, second), 0.5F, 1.0e-4F);
    EXPECT_NEAR(position.z, 0.0F, 1.0e-4F);
}

// The gizmo keeps its size on the screen, so its length in the world grows with the distance of the eye.
TEST_F(GizmoTest, KeepsItsSizeOnTheScreen) {
    const Gizmo gizmo({});
    EXPECT_NEAR(size(gizmo, view({0.0F, 0.0F, 10.0F})) / size(gizmo, view({0.0F, 0.0F, 5.0F})), 2.0F, 1.0e-3F);
}

// A finger reaches farther around a handle than the mouse does.
TEST_F(GizmoTest, GivesAFingerAWiderReach) {
    const Gizmo gizmo({});
    const GizmoView seen = view({0.0F, 0.0F, 6.0F});
    const math::Vec2 near = at(seen, {}) + math::Vec2{-14.0F, 14.0F};
    EXPECT_EQ(gizmo.hit(seen, near, false), nullptr);
    const GizmoHandle* touched = gizmo.hit(seen, near, true);
    ASSERT_NE(touched, nullptr);
    EXPECT_EQ(touched->getName(), "moveView");
}

// The keys and sticks drag the picked handle from its grab point as a pointer would, and the next handle skips the ones that hide.
TEST_F(GizmoTest, SteersThePickedHandle) {
    Gizmo gizmo({});
    const GizmoView seen = view({0.0F, 0.0F, 6.0F});
    EXPECT_TRUE(gizmo.steer(seen, {20.0F, 0.0F}));
    EXPECT_TRUE(gizmo.isSteering());
    EXPECT_EQ(held(gizmo), "moveX");
    EXPECT_GT(gizmo.getTransform().position.x, 0.0F);
    gizmo.release();

    gizmo.focusNext(seen, 1);
    ASSERT_NE(gizmo.getFocus(), nullptr);
    EXPECT_EQ(gizmo.getFocus()->getName(), "moveY");
    gizmo.focusNext(seen, 1);
    EXPECT_NE(gizmo.getFocus()->getName(), "moveZ");
}

// An app that keeps the target inside a box writes the kept transform back during a drag, and the drag goes on from where it started, so the clamp never drifts.
TEST_F(GizmoTest, KeepsADragWhoseTargetTheAppConstrains) {
    const GizmoView seen = view({3.0F, 2.0F, 6.0F});
    Gizmo free({});
    const float length = size(free, seen);
    const math::Vec2 grab = at(seen, kX * (0.6F * length));
    ASSERT_TRUE(free.press(seen, grab, false));
    free.drag(seen, grab + math::Vec2{60.0F, 0.0F});
    const float expected = free.getTransform().position.x;

    Gizmo kept({});
    ASSERT_TRUE(kept.press(seen, grab, false));
    kept.drag(seen, grab + math::Vec2{40.0F, 0.0F});
    kept.setTransform({.position = {0.1F, 0.0F, 0.0F}, .rotation = math::Quat::identity(), .scale = {1.0F, 1.0F, 1.0F}});
    EXPECT_TRUE(kept.isDragging());
    kept.drag(seen, grab + math::Vec2{60.0F, 0.0F});
    EXPECT_FLOAT_EQ(kept.getTransform().position.x, expected);
}

// A window that changes its size while a handle is held leaves the target where it is, and the drag goes on from the first point that the pointer reports in the new window.
TEST_F(GizmoTest, HoldsTheTargetStillWhileTheWindowChangesItsSize) {
    const GizmoView wide = view({0.0F, 0.0F, 6.0F}, {0.0F, 0.0F, 1280.0F, 720.0F});
    const GizmoView narrow = view({0.0F, 0.0F, 6.0F}, {0.0F, 0.0F, 390.0F, 844.0F});
    constexpr float kFrame = 1.0F / 60.0F;
    for (const GizmoMode mode : core::EnumNames<GizmoMode>::values()) {
        SCOPED_TRACE(core::EnumNames<GizmoMode>::name(mode));
        Gizmo gizmo({.mode = mode});
        const float length = size(gizmo, wide);
        const math::Vec2 grab = mode == GizmoMode::Rotate ? ringPoint(wide, 0.8F * length, 45.0F) : at(wide, kX * (0.6F * length));
        const math::Vec2 pointer = grab + math::Vec2{30.0F, 0.0F};
        gizmo.update(wide, {.pointer = grab, .down = true}, kFrame);
        ASSERT_TRUE(gizmo.update(wide, {.pointer = pointer, .down = true}, kFrame));
        const math::Transform3D kept = gizmo.getTransform();

        for (const math::Vec2 point : {pointer, pointer, math::Vec2{250.0F, 300.0F}}) {
            EXPECT_FALSE(gizmo.update(narrow, {.pointer = point, .down = true}, kFrame));
            EXPECT_TRUE(gizmo.isDragging());
            EXPECT_EQ(gizmo.getTransform().position, kept.position);
            EXPECT_EQ(gizmo.getTransform().rotation, kept.rotation);
            EXPECT_EQ(gizmo.getTransform().scale, kept.scale);
        }

        EXPECT_TRUE(gizmo.update(narrow, {.pointer = math::Vec2{270.0F, 300.0F}, .down = true}, kFrame));
        if (mode == GizmoMode::Move) {
            EXPECT_NEAR(at(narrow, gizmo.getTransform().position).x - at(narrow, kept.position).x, 20.0F, 1.0F);
        }
    }
}

// The keys and sticks go on from the handle where the new window shows it.
TEST_F(GizmoTest, SteersOnFromTheHandleOnceTheWindowChangesItsSize) {
    const GizmoView wide = view({0.0F, 0.0F, 6.0F}, {0.0F, 0.0F, 1280.0F, 720.0F});
    const GizmoView narrow = view({0.0F, 0.0F, 6.0F}, {0.0F, 0.0F, 390.0F, 844.0F});
    Gizmo gizmo({});
    ASSERT_TRUE(gizmo.steer(wide, {30.0F, 0.0F}));
    const math::Vec3 kept = gizmo.getTransform().position;

    ASSERT_TRUE(gizmo.steer(narrow, {5.0F, 0.0F}));
    EXPECT_TRUE(gizmo.isSteering());
    EXPECT_NEAR(at(narrow, gizmo.getTransform().position).x - at(narrow, kept).x, 5.0F, 0.1F);
}

// A handle of a plugin is reached, held, dragged on the plane that faces the eye and drawn like the handles of the gizmo.
TEST_F(GizmoTest, ReachesAndDrawsTheHandleOfAPlugin) {
    Gizmo gizmo({});
    const auto range = std::make_shared<GizmoPointHandle>(GizmoPointHandle::Options{.name = "range", .point = {1.5F, 0.5F, 0.0F}, .anchor = math::Vec3{}});
    gizmo.addHandle(range);
    EXPECT_THROW(gizmo.addHandle(std::make_shared<GizmoPointHandle>(GizmoPointHandle::Options{.name = "range"})), std::invalid_argument);

    const GizmoView seen = view({0.0F, 0.0F, 6.0F});
    const math::Vec2 grab = at(seen, range->getPoint());
    const math::Vec2 pointer = grab + math::Vec2{30.0F, 0.0F};
    EXPECT_EQ(slide(gizmo, seen, grab, pointer), "range");
    EXPECT_LT(math::Vec2::distance(at(seen, range->getPoint()), pointer), 0.5F);
    EXPECT_EQ(gizmo.getTransform().position, math::Vec3{});

    gizmo.layout(seen);
    std::size_t spheres = 0;
    for (const GizmoPiece& piece : gizmo.getPieces()) {
        spheres += piece.shape == GizmoPiece::Shape::Sphere ? 1U : 0U;
    }
    EXPECT_EQ(spheres, 2U);

    EXPECT_TRUE(gizmo.removeHandle(*range));
    EXPECT_FALSE(gizmo.removeHandle(*range));
}

// A handle that changes the mode and removes itself as its drag ends hears one end, whatever ended the drag.
TEST_F(GizmoTest, LetsAHandleChangeTheGizmoAsItsDragEnds) {
    class Marker final : public GizmoHandle {
      public:
        explicit Marker(Gizmo& owner) : gizmo(owner) {}

        [[nodiscard]] std::string_view getName() const noexcept override {
            return "marker";
        }
        [[nodiscard]] float getOpacity(const Context&) const override {
            return 1.0F;
        }
        [[nodiscard]] std::optional<float> getDistance(const Context&, const math::Ray3D&) const override {
            return 0.0F;
        }
        [[nodiscard]] std::optional<math::Vec2> getGrabPoint(const Context&) const override {
            return std::nullopt;
        }
        void begin(const Context&, const math::Ray3D&, bool) override {}
        bool drag(const Context&, const math::Ray3D&) override {
            return false;
        }
        void end() override {
            ++ends;
            gizmo.nextMode();
            gizmo.removeHandle(*this);
        }
        void draw(const Context&, State, float, std::vector<GizmoPiece>&) const override {}

        int ends = 0;

      private:
        Gizmo& gizmo;
    };

    const GizmoView seen = view({0.0F, 0.0F, 6.0F});
    for (const bool released : {true, false}) {
        Gizmo gizmo({});
        const auto marker = std::make_shared<Marker>(gizmo);
        gizmo.addHandle(marker);
        ASSERT_TRUE(gizmo.press(seen, math::Vec2{}, false));
        ASSERT_EQ(held(gizmo), "marker");
        if (released) {
            gizmo.release();
        } else {
            gizmo.setSpace(Gizmo::Space::Local);
        }

        EXPECT_EQ(marker->ends, 1);
        EXPECT_FALSE(gizmo.isDragging());
        EXPECT_EQ(gizmo.getMode(), GizmoMode::Rotate);
        EXPECT_FALSE(gizmo.removeHandle(*marker));
    }
}

// A press that went down on the arrow and let go farther along it before the frame came moves the target as it does over some frames.
TEST_F(GizmoTest, DragsWithAPressThatEndedBeforeItsFrame) {
    Gizmo slow({});
    Gizmo smooth({});
    const GizmoView seen = view({3.0F, 2.0F, 6.0F});
    const math::Vec2 grab = at(seen, kX * (0.6F * size(slow, seen)));
    const math::Vec2 pointer = grab + math::Vec2{60.0F, 10.0F};
    EXPECT_EQ(slide(smooth, seen, grab, pointer), "moveX");
    EXPECT_TRUE(slow.update(seen, {.pointer = pointer, .start = grab}, 0.1F));
    EXPECT_FALSE(slow.isDragging());
    EXPECT_NEAR(slow.getTransform().position.x, smooth.getTransform().position.x, 1.0e-4F);

    // The pointer that hovers there afterwards moves nothing.
    EXPECT_FALSE(slow.update(seen, {.pointer = pointer + math::Vec2{50.0F, 0.0F}}, 0.1F));
}

// A controller drags with rays of its own, which need not come from the eye: a ray from the side that ends on the axis moves the target to that point of the axis.
TEST_F(GizmoTest, DragsWithRaysOfAController) {
    Gizmo gizmo({});
    const GizmoView seen = view({3.0F, 2.0F, 6.0F});
    const float length = size(gizmo, seen);
    const math::Vec3 controller{2.0F, 1.5F, 3.0F};
    const math::Vec3 grab = kX * (0.6F * length);
    ASSERT_TRUE(gizmo.press(seen, math::Ray3D::between(controller, grab), false));
    EXPECT_EQ(held(gizmo), "moveX");
    EXPECT_TRUE(gizmo.drag(seen, math::Ray3D::between(controller, grab + kX * 0.5F)));
    gizmo.release();
    EXPECT_NEAR(gizmo.getTransform().position.x, 0.5F, 1.0e-4F);

    gizmo.setMode(GizmoMode::Rotate);
    gizmo.setTransform({});
    const float radius = 0.8F * size(gizmo, seen);
    const math::Vec3 start = (kX + kY).getNormalized() * radius;
    const math::Vec3 end = (kY - kX).getNormalized() * radius;
    ASSERT_TRUE(gizmo.press(seen, math::Ray3D::between({0.5F, 0.5F, 4.0F}, start), false));
    gizmo.drag(seen, math::Ray3D::between({0.5F, 0.5F, 4.0F}, kY * radius));
    gizmo.drag(seen, math::Ray3D::between({0.5F, 0.5F, 4.0F}, end));
    gizmo.release();
    EXPECT_NEAR(angleAround(gizmo.getTransform().rotation, kZ), math::Math::kHalfPi, 1.0e-3F);
}

// The closest points of a ray and a segment keep the ray from its origin on and the segment between its ends.
TEST_F(GizmoTest, FindsTheClosestPointsOfARayAndASegment) {
    const math::Ray3D ray{.origin = {}, .direction = kX};
    const auto [onRay, onSegment] = GizmoDrag::getClosestPoints(ray, {1.0F, 1.0F, 0.0F}, {1.0F, 1.0F, 1.0F});
    EXPECT_EQ(onRay, (math::Vec3{1.0F, 0.0F, 0.0F}));
    EXPECT_EQ(onSegment, (math::Vec3{1.0F, 1.0F, 0.0F}));

    const auto [behind, end] = GizmoDrag::getClosestPoints(ray, {-2.0F, 1.0F, 0.0F}, {-1.0F, 1.0F, 0.0F});
    EXPECT_EQ(behind, math::Vec3{});
    EXPECT_EQ(end, (math::Vec3{-1.0F, 1.0F, 0.0F}));
}

TEST_F(GizmoTest, RefusesOptionsItCannotUse) {
    EXPECT_THROW(Gizmo({.modes = {.move = false, .rotate = false, .scale = false}}), std::invalid_argument);
    EXPECT_THROW(Gizmo({.modes = {.move = false, .rotate = true, .scale = true}}), std::invalid_argument);
    EXPECT_THROW(Gizmo({.size = 0.0F}), std::invalid_argument);
    EXPECT_THROW(Gizmo({.snap = {.move = -1.0F, .rotate = 0.0F, .scale = 0.0F}}), std::invalid_argument);

    Gizmo gizmo({.modes = {.move = true, .rotate = false, .scale = false}});
    EXPECT_THROW(gizmo.setMode(GizmoMode::Rotate), std::invalid_argument);
    gizmo.nextMode();
    EXPECT_EQ(gizmo.getMode(), GizmoMode::Move);
    EXPECT_THROW(gizmo.setTransform({.position = {}, .rotation = math::Quat::identity(), .scale = {0.0F, 1.0F, 1.0F}}), std::invalid_argument);
}

} // namespace haylen::graphics
