#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/animation/Animation3DPlugin.hpp"
#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/animation/ClipPlayer3D.hpp"
#include "haylen/3d/animation/PoseBatch3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/animation/Skin3D.hpp"
#include "haylen/3d/animation/Timeline3D.hpp"
#include "haylen/3d/animation/TimelinePlayer3D.hpp"
#include "haylen/3d/animation/Track3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::animation3d {

// An app that redraws on change keeps drawing while a 3D animation moves by itself, and rests once nothing moves.
class Animation3DRedrawTest : public ::testing::Test {
  protected:
    void SetUp() override {
        app.frames(10);
        ASSERT_EQ(drawn(30), 0U);
    }

    // A clip of one second that moves the hand from zero to one meter up.
    static std::shared_ptr<const Clip3D> raise() {
        std::vector<Track3D> tracks;
        tracks.push_back(Track3D({.target = "Hand", .property = "position", .type = Track3D::Type::Vec3, .times = {0.0F, 1.0F}, .values = {0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F}}));
        return std::make_shared<const Clip3D>(Clip3D({.name = "raise", .tracks = std::move(tracks)}));
    }

    // Runs frames and returns how many of them the device committed.
    [[nodiscard]] std::uint64_t drawn(int count) {
        const std::uint64_t before = app.device().getGpu().getCommittedFrames();
        app.frames(count);
        return app.device().getGpu().getCommittedFrames() - before;
    }

    // The frames that an engine draws after the last change, so state that follows a frame behind shows.
    void settle() {
        app.frames(static_cast<int>(core::Engine::kSettleFrames) + 2);
    }

    test::EngineFixture app{{{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "window": {"redraw": "onChange"}})"}}};
};

TEST_F(Animation3DRedrawTest, DrawsWhileAnAnimatorPlays) {
    const std::shared_ptr<nodes::World> world = app.engine().getService<nodes::NodesPlugin>().createWorld();
    const std::shared_ptr<nodes3d::NodeTree3D> tree = world->getTree<nodes3d::NodeTree3D>();
    const nodes3d::Node3D arm = tree->add({.name = "Arm"});
    const nodes3d::Node3D hand = arm.add({.name = "Hand"});
    Animator3D animator(arm.addComponent(app.engine().getService<animation3d::Animation3DPlugin>().getAnimatorType(), {{"clip", "raise"}}));
    animator.addClip(raise());
    EXPECT_EQ(drawn(30), 30U);
    EXPECT_NEAR(hand.getPosition().y, 0.5F, 1e-3F);

    // A paused animator, a node that is off and a game that pauses its tree move nothing.
    animator.setPaused(true);
    settle();
    EXPECT_EQ(drawn(30), 0U);
    animator.setPaused(false);
    nodes3d::Node3D node = arm;
    node.setEnabled(false);
    settle();
    EXPECT_EQ(drawn(30), 0U);
    node.setEnabled(true);
    app.engine().setPaused(true);
    settle();
    EXPECT_EQ(drawn(30), 0U);
}

TEST_F(Animation3DRedrawTest, DrawsWhileAClipPlayerAPoseBatchOrATimelinePlayerMoves) {
    animation3d::Animation3DPlugin& plugin = app.engine().getService<animation3d::Animation3DPlugin>();
    auto player = std::make_shared<ClipPlayer3D>(raise(), ClipPlayer3D::Options{.loop = animation::Loop::Once});
    plugin.track(player);
    EXPECT_EQ(drawn(10), 10U);
    player->update(2.0F);
    EXPECT_TRUE(player->isFinished());
    settle();
    EXPECT_EQ(drawn(30), 0U);

    auto skeleton = std::make_shared<const Skeleton3D>(std::vector<Skeleton3D::Bone>{{.name = "Hand"}});
    auto skin = std::make_shared<const Skin3D>(skeleton, std::vector<Skin3D::Joint>{{.bone = 0, .inverseBindMatrix = math::Mat4::identity()}});
    auto batch = std::make_shared<PoseBatch3D>(skin);
    plugin.track(batch);
    static_cast<void>(batch->add(raise()));
    EXPECT_EQ(drawn(10), 10U);
    batch->setSpeed(0, 0.0F);
    settle();
    EXPECT_EQ(drawn(30), 0U);

    const std::shared_ptr<nodes::World> world = app.engine().getService<nodes::NodesPlugin>().createWorld();
    const nodes3d::Node3D stage = world->getTree<nodes3d::NodeTree3D>()->add({.name = "Stage"});
    const core::Json description{{"duration", 5}};
    auto timeline = std::make_shared<const Timeline3D>(Timeline3D::read(core::JsonReader(description, "scene.timeline")));
    auto sequence = std::make_shared<TimelinePlayer3D>(timeline, stage, app.engine().getService<nodes::NodesPlugin>().getComponentTypes(), TimelinePlayer3D::Options{});
    plugin.track(sequence);
    EXPECT_EQ(drawn(10), 10U);
    sequence->pause();
    settle();
    EXPECT_EQ(drawn(30), 0U);
}

} // namespace haylen::animation3d
