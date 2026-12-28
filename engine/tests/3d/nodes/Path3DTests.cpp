#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/nodes/Path3D.hpp"
#include "haylen/3d/nodes/PathFollower3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Spline3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"
#include "support/LogListener.hpp"

namespace haylen::nodes3d {

// A track of ten meters along x on a node that stands at `(0, 1, 0)`, and the nodes that travel it.
class Path3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] nodes::Component add(Node3D node, std::string_view type, const core::Json& options) {
        return node.addComponent(app.engine().getService<nodes::NodesPlugin>().getComponentTypes().find(type), options);
    }

    [[nodiscard]] Path3D addTrack(const core::Json& more = core::Json::object()) {
        core::Json options{{"points", {{0.0F, 0.0F, 0.0F}, {10.0F, 0.0F, 0.0F}}}, {"kind", "linear"}};
        options.update(more);
        return Path3D(add(track, "path3d", options));
    }

    [[nodiscard]] static float distanceOf(const PathFollower3D& follower) {
        return static_cast<float>(follower.getComponent().get("distance").getNumber());
    }

    static void expectNear(math::Vec3 actual, math::Vec3 expected) {
        EXPECT_NEAR(actual.x, expected.x, 1e-3F);
        EXPECT_NEAR(actual.y, expected.y, 1e-3F);
        EXPECT_NEAR(actual.z, expected.z, 1e-3F);
    }

    // Where a node faces and where its up points.
    static void expectTurned(const math::Quat& rotation, math::Vec3 forward, math::Vec3 up) {
        expectNear(rotation.rotate(math::Vec3::forward()), forward);
        expectNear(rotation.rotate(math::Vec3::up()), up);
    }

    test::EngineFixture app;
    std::shared_ptr<nodes::World> world = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<NodeTree3D> tree = world->getTree<NodeTree3D>();
    Node3D track = tree->add({.name = "Track", .position = {0.0F, 1.0F, 0.0F}});
};

TEST_F(Path3DTest, PlacesWhatStandsOnItWithTheTiltsOfItsPoints) {
    const float quarter = std::numbers::pi_v<float> / 2.0F;
    const Path3D path = addTrack({{"tilts", {0.0F, quarter}}});
    EXPECT_NEAR(path.getLength(), 10.0F, 1e-4F);
    expectNear(path.getPlace(2.5F).position, {2.5F, 1.0F, 0.0F});
    expectTurned(path.getPlace(0.0F).rotation, {1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F});

    // A turn around the way ahead by the right hand leans to the right, half as far in the middle, and an open path stops at its end.
    const float half = std::numbers::sqrt2_v<float> / 2.0F;
    expectTurned(path.getPlace(5.0F).rotation, {1.0F, 0.0F, 0.0F}, {0.0F, half, half});
    expectTurned(path.getPlace(50.0F).rotation, {1.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 1.0F});
    expectNear(path.getPlace(50.0F).position, {10.0F, 1.0F, 0.0F});
    EXPECT_NEAR(path.getClosestDistance({7.0F, 4.0F, 2.0F}), 7.0F, 1e-2F);

    // A refused list of tilts leaves the path as it was.
    nodes::Component component = path.getComponent();
    const core::Variant three = core::Variant::fromList({core::Variant::fromNumber(0.0), core::Variant::fromNumber(0.0), core::Variant::fromNumber(0.0)});
    EXPECT_THROW(component.set("tilts", three), std::invalid_argument);
    expectTurned(path.getPlace(10.0F).rotation, {1.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 1.0F});
}

// A sign that takes its place in every frame goes on while the track grows from nothing.
TEST_F(Path3DTest, TurnsWithANodeScaledToNothing) {
    const Path3D path = addTrack();
    track.setRotation(math::Quat::fromAxisAngle(math::Vec3::up(), std::numbers::pi_v<float> / 2.0F));
    track.setScale({});
    const Path3D::Place place = path.getPlace(5.0F);
    expectNear(place.position, {0.0F, 1.0F, 0.0F});
    expectTurned(place.rotation, {0.0F, 0.0F, -1.0F}, {0.0F, 1.0F, 0.0F});
}

// A loop that stands on its edge turns the up of an upright path over at the top, while the carried one points at the middle all the way around.
TEST_F(Path3DTest, CarriesItsUpThroughALoop) {
    const Path3D path(add(tree->add({}), "path3d", {{"orientation", "carried"}}));
    EXPECT_FLOAT_EQ(path.getLength(), 0.0F);
    EXPECT_THROW(static_cast<void>(path.getPlace(0.0F)), std::logic_error);

    path.setSpline(math::Spline3D::ellipse({0.0F, 5.0F, 0.0F}, {5.0F, 0.0F, 0.0F}, {0.0F, 5.0F, 0.0F}, -std::numbers::pi_v<float> / 2.0F, std::numbers::pi_v<float> * 1.5F));
    const float length = path.getLength();
    EXPECT_NEAR(length, 10.0F * std::numbers::pi_v<float>, 0.05F);
    for (const float share : {0.0F, 0.2F, 0.5F, 0.8F}) {
        const Path3D::Place place = path.getPlace(length * share);
        expectNear(place.position + place.rotation.rotate(math::Vec3::up()) * 5.0F, {0.0F, 5.0F, 0.0F});
    }

    nodes::Component component = path.getComponent();
    component.set("orientation", core::Variant::fromString("upright"));
    EXPECT_GT(path.getPlace(length * 0.5F).rotation.rotate(math::Vec3::up()).y, 0.99F);

    // A closed path goes around, in both directions.
    expectNear(path.getPlace(length * 1.25F).position, path.getPlace(length * 0.25F).position);
    expectNear(path.getPlace(length * -0.75F).position, path.getPlace(length * 0.25F).position);
}

TEST_F(Path3DTest, MovesItsFollowersThroughTheEndsOfThePath) {
    static_cast<void>(addTrack());
    std::vector<std::string> told;
    // clang-format off
    const auto ride = [&](const std::string& loop) {
        const PathFollower3D follower(add(tree->add({.name = loop}), "pathFollower3d", {{"path", "Track"}, {"speed", 6.0F}, {"loop", loop}}));
        static_cast<void>(follower.onComplete([&told, loop](const PathFollower3D::Passage& passage) { told.push_back(loop + " completes at " + std::to_string(static_cast<int>(passage.distance))); }));
        static_cast<void>(follower.onLoop([&told, loop](const PathFollower3D::Passage& passage) { told.push_back(loop + " starts over " + std::to_string(passage.passes)); }));
        return follower;
    };
    // clang-format on
    const PathFollower3D once = ride("once");
    const PathFollower3D around = ride("loop");
    const PathFollower3D back = ride("pingPong");

    // Two seconds make twelve meters of a way of ten.
    app.frames(20, 0.1);
    EXPECT_NEAR(distanceOf(once), 10.0F, 1e-3F);
    EXPECT_NEAR(distanceOf(around), 2.0F, 1e-3F);
    EXPECT_NEAR(distanceOf(back), 8.0F, 1e-3F);
    expectNear(tree->find("pingPong").getPosition(), {8.0F, 1.0F, 0.0F});
    EXPECT_EQ(told, (std::vector<std::string>{"once completes at 10", "loop starts over 1"}));

    // The follower that turned goes on back to the start, also as a clone.
    const Node3D copy = tree->find("pingPong").clone();
    app.frames(10, 0.1);
    EXPECT_NEAR(distanceOf(back), 2.0F, 1e-3F);
    expectNear(copy.getPosition(), {2.0F, 1.0F, 0.0F});
    EXPECT_EQ(told.size(), 2U);
}

TEST_F(Path3DTest, TellsNoEndOfAFollowerThatAListenerTookAway) {
    static_cast<void>(addTrack());
    int ends = 0;
    std::array<Node3D, 2> cars{tree->add({}), tree->add({})};
    for (std::size_t index = 0; index < cars.size(); ++index) {
        const PathFollower3D follower(add(cars[index], "pathFollower3d", {{"path", "Track"}, {"speed", 600.0F}, {"loop", "once"}}));
        // clang-format off
        static_cast<void>(follower.onComplete([&ends, &other = cars[1 - index]](const PathFollower3D::Passage&) {
            ++ends;
            other.destroy();
        }));
        // clang-format on
    }

    app.frames(3, 0.1);
    EXPECT_EQ(ends, 1);
}

TEST_F(Path3DTest, TurnsItsFollowersAsFarAsTheyAsk) {
    static_cast<void>(addTrack({{"points", {{0.0F, 0.0F, 0.0F}, {3.0F, 4.0F, 0.0F}}}, {"tilts", {0.5F, 0.5F}}}));
    const Node3D none = tree->add({.name = "none", .rotation = math::Quat::fromAxisAngle(math::Vec3::up(), 1.0F)});
    const Node3D yaw = tree->add({.name = "yaw"});
    const Node3D direction = tree->add({.name = "direction"});
    const Node3D behind = tree->add({.name = "behind"});
    static_cast<void>(add(none, "pathFollower3d", {{"path", "Track"}, {"turning", "none"}}));
    static_cast<void>(add(yaw, "pathFollower3d", {{"path", "Track"}, {"turning", "yaw"}}));
    static_cast<void>(add(direction, "pathFollower3d", {{"path", "Track"}, {"turning", "direction"}, {"offsetPosition", {0.0F, 0.0F, 1.0F}}, {"distance", 1.0F}}));
    static_cast<void>(add(behind, "pathFollower3d", {{"path", "Track"}, {"turning", "yaw"}, {"distance", 5.0F}, {"speed", -1.0F}, {"facesTravel", true}}));
    app.frames(1, 0.1);
    EXPECT_TRUE(math::Quat::approximately(none.getRotation(), math::Quat::fromAxisAngle(math::Vec3::up(), 1.0F), 1e-4F));
    expectTurned(yaw.getRotation(), {1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F});
    expectTurned(direction.getRotation(), {0.6F, 0.8F, 0.0F}, {-0.8F, 0.6F, 0.0F});
    expectNear(direction.getPosition(), {0.0F, 1.0F, 0.0F});
    expectTurned(behind.getRotation(), {-1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F});
}

// A follower below its path needs no name for it, and one that waits for a path takes it once it comes.
TEST_F(Path3DTest, FindsThePathOfAFollower) {
    const Node3D car = tree->add(track, {.name = "Car"});
    const PathFollower3D follower(add(car, "pathFollower3d", {{"distance", 4.0F}}));
    app.frames(1, 0.1);
    EXPECT_FALSE(follower.getPath());
    expectNear(car.getPosition(), {0.0F, 0.0F, 0.0F});

    const Path3D path = addTrack();
    app.frames(1, 0.1);
    ASSERT_TRUE(follower.getPath());
    EXPECT_FLOAT_EQ(follower.getPath()->getLength(), path.getLength());
    expectNear(car.getPosition(), {4.0F, 0.0F, 0.0F});
    EXPECT_THROW(PathFollower3D(path.getComponent()), std::invalid_argument);
}

// The log names each missing node once, however many frames look for it.
TEST_F(Path3DTest, WarnsOfEveryMissingNodeThatAFollowerIsGiven) {
    std::vector<std::string> warnings;
    // clang-format off
    test::LogListener listener([&warnings](core::Log::Level level, std::string_view line) {
        if (level == core::Log::Level::Warning) {
            warnings.emplace_back(line);
        }
    });
    // clang-format on
    nodes::Component chaser = add(tree->add({.name = "Chaser"}), "follow3d", {{"target", "Nowhere"}});
    nodes::Component traveller = add(tree->add({.name = "Traveller"}), "pathFollower3d", {{"path", "Nowhere"}});
    app.frames(3);
    EXPECT_EQ(warnings.size(), 2U);

    chaser.set("target", core::Variant::fromString("Elsewhere"));
    traveller.set("path", core::Variant::fromString("Elsewhere"));
    app.frames(3);
    listener.stop();
    ASSERT_EQ(warnings.size(), 4U);
    EXPECT_NE(warnings[2].find("Elsewhere"), std::string::npos);
    EXPECT_NE(warnings[3].find("Elsewhere"), std::string::npos);
}

// The physics reads a kinematic body in its step, so a follower in the fixed steps moves by whole steps alone.
TEST_F(Path3DTest, MovesAFollowerWithTheFixedSteps) {
    static_cast<void>(addTrack());
    const PathFollower3D follower(add(tree->add({}), "pathFollower3d", {{"path", "Track"}, {"speed", 6.0F}, {"fixedStep", true}}));
    app.frames(1, 1.0 / 240.0);
    EXPECT_FLOAT_EQ(distanceOf(follower), 0.0F);
    app.frames(60, 1.0 / 60.0);
    EXPECT_NEAR(distanceOf(follower), 6.0F, 0.11F);
}

// The followers settle in one frame whatever order they came in, also when the node they follow hangs from another follower.
TEST_F(Path3DTest, FollowsAnotherNodeWithTheChosenParts) {
    Node3D last = tree->add({.name = "Last", .scale = {2.0F, 2.0F, 2.0F}});
    Node3D middle = tree->add({.name = "Middle"});
    const Node3D tip = tree->add(middle, {.name = "Tip", .position = {0.0F, 1.0F, 0.0F}});
    Node3D leader = tree->add({.name = "Leader", .scale = {3.0F, 3.0F, 3.0F}});
    static_cast<void>(add(last, "follow3d", {{"target", "Middle/Tip"}, {"followRotation", false}}));
    static_cast<void>(add(middle, "follow3d", {{"target", "Leader"}, {"offsetPosition", {1.0F, 0.0F, 0.0F}}, {"followScale", true}}));
    leader.setPosition({5.0F, 0.0F, 0.0F});
    leader.setRotation(math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, std::numbers::pi_v<float> / 2.0F));
    app.frames(1, 0.1);
    expectNear(middle.getPosition(), {5.0F, 3.0F, 0.0F});
    expectNear(middle.getScale(), {3.0F, 3.0F, 3.0F});
    expectNear(last.getPosition(), {2.0F, 3.0F, 0.0F});
    expectNear(last.getScale(), {2.0F, 2.0F, 2.0F});
    EXPECT_TRUE(math::Quat::approximately(last.getRotation(), math::Quat::identity(), 1e-4F));

    // A target that goes leaves its followers where they are.
    leader.destroy();
    app.frames(1, 0.1);
    expectNear(middle.getPosition(), {5.0F, 3.0F, 0.0F});
    expectNear(tip.getWorldPosition(), {2.0F, 3.0F, 0.0F});

    // A chain of 20,000 followers that came in from its end settles in one frame too, whatever the stack of the thread holds.
    constexpr int kSide = 28;
    std::vector<Node3D> links;
    std::vector<std::string> paths;
    for (int root = 0; root < kSide; ++root) {
        const Node3D trunk = tree->add({.name = std::to_string(root)});
        for (int branch = 0; branch < kSide; ++branch) {
            const Node3D limb = tree->add(trunk, {.name = std::to_string(branch)});
            for (int leaf = 0; leaf < kSide; ++leaf) {
                links.push_back(tree->add(limb, {.name = std::to_string(leaf)}));
                paths.push_back(links.back().getPath());
            }
        }
    }
    for (std::size_t index = links.size() - 1; index > 0; --index) {
        static_cast<void>(add(links[index], "follow3d", {{"target", paths[index - 1]}}));
    }

    links.front().setPosition({7.0F, 0.0F, 0.0F});
    app.frames(1, 0.1);
    expectNear(links.back().getWorldPosition(), {7.0F, 0.0F, 0.0F});
}

// A parent that shrinks to nothing passes sizes so small that its space has no inverse left before it reaches zero, and its follower waits there until the parent grows again.
TEST_F(Path3DTest, LeavesAFollowerWhereItIsWhileItsParentIsScaledToNothing) {
    static_cast<void>(tree->add({.name = "Leader", .position = {6.0F, 0.0F, 0.0F}}));
    Node3D holder = tree->add({.name = "Holder"});
    const Node3D follower = tree->add(holder, {.name = "Follower", .position = {1.0F, 2.0F, 3.0F}});
    static_cast<void>(add(follower, "follow3d", {{"target", "Leader"}}));
    for (const float scale : {1e-16F, 0.0F}) {
        holder.setScale({scale, scale, scale});
        app.frames(1, 0.1);
        ASSERT_EQ(app.engine().getError(), nullptr) << app.engine().getError()->what();
        expectNear(follower.getPosition(), {1.0F, 2.0F, 3.0F});
    }

    holder.setScale({2.0F, 2.0F, 2.0F});
    app.frames(1, 0.1);
    expectNear(follower.getPosition(), {3.0F, 0.0F, 0.0F});
}

} // namespace haylen::nodes3d
