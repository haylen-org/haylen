#include <gtest/gtest.h>

#include <array>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/nodes/WorldCells3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/Prefab.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"
#include "support/FakeAssetSource.hpp"

namespace haylen::nodes3d {

// A harbor at the origin and a market 200 meters down the road, each in a file of its own with a far view, whose nodes load within 50 meters and leave past 70, seen by a viewer that the tests move along the road. The files of the content server reach the device when a test lets them.
class WorldCells3DTest : public ::testing::Test {
  protected:
    using State = WorldCells3D::State;

    WorldCells3DTest() : fixture(getFiles()), world(getNodes().createWorld()), tree(world->getTree<NodeTree3D>()), cells(std::make_unique<WorldCells3D>(getNodes(), getAssets(), *tree, WorldCells3D::Options{.loadDistance = 50.0F, .unloadMargin = 20.0F, .maxLoads = 1, .retryDelay = 1.0F, .fadeDuration = 0.25F})) {
        getAssets().defineGroup("harbor", {{.path = "crane.prefab"}});
        cells->stateChanged.connect([this](const WorldCells3D::Change& change) { heard.push_back(change.name + " " + std::string(core::EnumNames<State>::name(change.state))); });
        cells->add({.name = "harbor", .prefab = of("harbor.prefab"), .farPrefab = of("harbor-far.prefab"), .bounds = kBounds, .group = "harbor"});
        cells->add({.name = "market", .prefab = of("market.prefab"), .position = {200.0F, 0.0F, 0.0F}, .bounds = kBounds});

        // clang-format off
        source = getAssets().addSource(std::make_shared<test::FakeAssetSource>(
            [this](std::string_view path) { return path != remote; },
            [this](std::vector<std::string>, assets::Source::Progress, assets::Source::Completion done) { download = std::move(done); }));
        // clang-format on
    }

    [[nodiscard]] static std::map<std::string, std::string> getFiles() {
        return {
            {"content/harbor.prefab", R"({"dimension": 3, "name": "harbor", "children": [{"prefab": "crane.prefab"}, {"name": "gate"}]})"},
            {"content/harbor-far.prefab", R"({"dimension": 3, "name": "skyline"})"},
            {"content/crane.prefab", R"({"dimension": 3, "name": "crane"})"},
            {"content/market.prefab", R"({"dimension": 3, "name": "market"})"},
        };
    }

    [[nodiscard]] static std::shared_ptr<const nodes::Prefab> of(const std::string& path) {
        return std::make_shared<const nodes::Prefab>(nodes::Prefab::of(path, nodes::Dimension::ThreeD));
    }

    [[nodiscard]] nodes::NodesPlugin& getNodes() {
        return fixture.engine().getService<nodes::NodesPlugin>();
    }
    [[nodiscard]] assets::Manager& getAssets() {
        return fixture.engine().getAssets();
    }

    // Updates the cells for a viewer that stands so many meters from the bounds of the harbor.
    void look(float distance, float seconds = 0.1F) {
        cells->update(std::array{math::Vec3{kBounds.max.x + distance, 0.0F, 0.0F}}, seconds);
    }

    // Plays frames until nothing in reach of the last update is awaited.
    [[nodiscard]] bool settle() {
        return fixture.frameUntil([this] { return cells->getProgress() == 1.0F; });
    }

    // Lets the download that the cells wait for end, with the reason for one that fails.
    void finishDownload(const std::string& error) {
        ASSERT_TRUE(fixture.frameUntil([this] { return static_cast<bool>(download); }));
        remote = error.empty() ? std::string() : remote;
        // clang-format off
        fixture.engine().getJobs().postToFrame([done = std::exchange(download, nullptr), error] { done(error.empty() ? core::Result<void>() : core::Result<void>(core::Failure{.message = error})); });
        // clang-format on
    }

    static constexpr math::Box3D kBounds{{-10.0F, 0.0F, -10.0F}, {10.0F, 20.0F, 10.0F}};

    test::EngineFixture fixture;
    std::shared_ptr<nodes::World> world;
    std::shared_ptr<NodeTree3D> tree;
    std::unique_ptr<WorldCells3D> cells;
    std::vector<std::string> heard;
    std::string remote;
    assets::Source::Completion download;
    core::Connection source;
};

TEST_F(WorldCells3DTest, LoadsNearAViewerAndLeavesPastTheMargin) {
    look(60.0F);
    ASSERT_TRUE(settle());
    EXPECT_TRUE(tree->find("cells/harbor/far/skyline").isValid());
    EXPECT_FALSE(cells->getNode("harbor").isValid());
    EXPECT_FALSE(tree->find("cells/market").isValid());

    look(49.0F);
    EXPECT_EQ(cells->getState("harbor"), State::Loading);
    ASSERT_TRUE(settle());
    const nodes::Component levels = tree->find("cells/harbor").findComponent(getNodes().getComponentTypes().find("lodGroup3d"));
    EXPECT_EQ(cells->getNode("harbor"), tree->find("cells/harbor/harbor"));
    EXPECT_TRUE(cells->getNode("harbor").find("crane").isValid());
    EXPECT_EQ(levels.get("minLodLevel").to<int>(), 0);
    EXPECT_TRUE(getAssets().isGroupLoaded("harbor"));

    // Within the margin the nodes stay. Past it the far view shows first, and the nodes leave once it faded in.
    look(69.0F);
    EXPECT_EQ(cells->getState("harbor"), State::Loaded);
    look(71.0F);
    EXPECT_EQ(cells->getState("harbor"), State::Unloading);
    EXPECT_EQ(levels.get("minLodLevel").to<int>(), 1);
    look(71.0F, 0.2F);
    EXPECT_TRUE(cells->getNode("harbor").isValid());
    look(71.0F, 0.2F);
    EXPECT_EQ(cells->getState("harbor"), State::Unloaded);
    EXPECT_FALSE(tree->find("cells/harbor/harbor").isValid());
    EXPECT_TRUE(tree->find("cells/harbor/far/skyline").isValid());
    EXPECT_FALSE(getAssets().isGroupLoaded("harbor"));

    look(60.0F);
    EXPECT_EQ(cells->getState("harbor"), State::Unloaded);
    EXPECT_EQ(heard, (std::vector<std::string>{"harbor loading", "harbor loaded", "harbor unloading", "harbor unloaded"}));
}

// The viewer turns back while the content of the harbor still downloads, so its nodes never join the tree and the market takes the one place among the loads.
TEST_F(WorldCells3DTest, GivesUpALoadThatNoViewerNeedsAnymore) {
    remote = "harbor.prefab";
    look(0.0F);
    ASSERT_TRUE(fixture.frameUntil([this] { return static_cast<bool>(download); }));
    EXPECT_EQ(cells->getState("harbor"), State::Loading);

    look(180.0F);
    EXPECT_EQ(cells->getState("harbor"), State::Unloaded);
    EXPECT_FALSE(getAssets().isGroupLoaded("harbor"));
    ASSERT_TRUE(settle());
    EXPECT_EQ(cells->getState("market"), State::Loaded);

    finishDownload("");
    fixture.frames(3);
    EXPECT_FALSE(tree->find("cells/harbor/harbor").isValid());
    EXPECT_EQ(cells->count(State::Loaded), 1U);
}

// The cells outlive their world while the group of the harbor still downloads, so the download finds no tree to build in.
TEST_F(WorldCells3DTest, EndsWhenItsWorldGoesDuringALoad) {
    remote = "crane.prefab";
    look(0.0F);
    ASSERT_TRUE(fixture.frameUntil([this] { return static_cast<bool>(download); }));
    const core::Lifetime alive = cells->getLifetime();
    world.reset();
    tree.reset();

    finishDownload("");
    EXPECT_TRUE(fixture.frameUntil([&alive] { return alive.isEnded(); }));
}

TEST_F(WorldCells3DTest, TriesACellThatFailedAgain) {
    std::vector<std::string> failures;
    remote = "harbor.prefab";
    look(0.0F);
    cells->whenReady([&failures](std::vector<std::string> reasons) { failures = std::move(reasons); });
    finishDownload("The content server did not answer.");
    ASSERT_TRUE(fixture.frameUntil([&failures] { return !failures.empty(); }));
    ASSERT_EQ(failures.size(), 1U);
    EXPECT_TRUE(failures.front().starts_with("harbor: ")) << failures.front();
    EXPECT_NE(failures.front().find("The content server did not answer."), std::string::npos) << failures.front();
    EXPECT_EQ(cells->getState("harbor"), State::Failed);

    look(0.0F, 0.5F);
    EXPECT_EQ(cells->getState("harbor"), State::Failed);
    look(0.0F, 0.6F);
    EXPECT_EQ(cells->getState("harbor"), State::Loading);
    finishDownload("");
    ASSERT_TRUE(settle());
    EXPECT_EQ(cells->getState("harbor"), State::Loaded);
}

// The app saves what changed as a cell leaves, also when an update without a viewer takes the whole world out of reach, as the end of a scene does.
TEST_F(WorldCells3DTest, BringsTheNodesOfACellBackAsTheyLeft) {
    // clang-format off
    cells->stateChanged.connect([this](const WorldCells3D::Change& change) {
        if (change.state == State::Unloading) {
            cells->saveOverrides(change.name);
        }
    });
    // clang-format on
    look(0.0F);
    ASSERT_TRUE(settle());
    cells->getNode("harbor").find("crane").setPosition({3.0F, 0.0F, 0.0F});
    cells->getNode("harbor").find("gate").destroy();

    cells->update({}, 0.0F);
    EXPECT_EQ(cells->getOverrides("harbor"), core::Json::parse(R"({"nodes": {"crane": {"position": [3.0, 0.0, 0.0]}, "gate": false}})"));
    cells->update({}, 1.0F);
    EXPECT_FALSE(cells->getNode("harbor").isValid());

    look(0.0F);
    ASSERT_TRUE(settle());
    EXPECT_EQ(cells->getNode("harbor").find("crane").getPosition(), (math::Vec3{3.0F, 0.0F, 0.0F}));
    EXPECT_FALSE(cells->getNode("harbor").find("gate").isValid());
}

// Two cells leave in one update, whose first listener takes the other one away, adds one more and then ends them all.
TEST_F(WorldCells3DTest, LetsListenersChangeTheCellsThatAnUpdateWalks) {
    cells->setOptions({.loadDistance = 120.0F, .unloadMargin = 0.0F, .fadeDuration = 0.0F});
    look(90.0F);
    ASSERT_TRUE(settle());
    ASSERT_EQ(cells->count(State::Loaded), 2U);

    // clang-format off
    cells->stateChanged.connect([this](const WorldCells3D::Change& change) {
        if (change.state == State::Unloading) {
            cells->remove(change.name == "harbor" ? "market" : "harbor");
            cells->add({.name = "park", .prefab = of("market.prefab"), .bounds = kBounds});
        } else if (change.state == State::Unloaded) {
            cells->destroy();
            cells.reset();
        }
    });
    // clang-format on
    cells->update({}, 0.0F);
    ASSERT_NE(cells, nullptr);
    EXPECT_EQ(cells->getNames(), (std::vector<std::string>{"harbor", "park"}));
    EXPECT_FALSE(tree->find("cells/market").isValid());

    cells->update({}, 0.0F);
    EXPECT_EQ(cells, nullptr);
    EXPECT_EQ(tree->size(), 0U);
}

// An island eight thousand kilometers away stands to the millimeter once the origin is near it, in cells that the app turned too, and a rollback over a move of the origin finds it again.
TEST_F(WorldCells3DTest, StandsFarFromZeroAsExactlyAsAtZero) {
    Node3D root = cells->getRoot();
    root.setRotation(math::Quat::fromAxisAngle(math::Vec3::up(), math::Math::kPi / 2.0F));
    cells->add({.name = "island", .prefab = of("market.prefab"), .position = {0.0, 0.0, 8000000.125}, .bounds = kBounds});
    tree->shiftOrigin({8000000.0, 0.0, 0.0});
    cells->update(std::array{math::Vec3{}}, 0.1F);
    ASSERT_TRUE(settle());

    // clang-format off
    const auto expectPlace = [this](math::Vec3 place) {
        const math::Vec3 stands = cells->getNode("island").getWorldPosition();
        EXPECT_TRUE(math::Vec3::approximately(stands, place, 1e-3F)) << stands.x << " " << stands.y << " " << stands.z;
    };
    // clang-format on

    // The quaternion of a right angle turns in 32 bits, so the test takes the place that it gives.
    const math::Vec3 first = cells->getNode("island").getWorldPosition();
    EXPECT_LT(first.getLength(), 2.0F);
    nodes::NodeTree::State state;
    tree->save(state);
    tree->shiftOrigin({64.0, 0.0, 32.0});
    expectPlace(first - math::Vec3{64.0F, 0.0F, 32.0F});
    tree->shiftOrigin({-8000064.0, 0.0, -32.0});
    tree->shiftOrigin({8000000.0, 0.0, 0.0});
    expectPlace(first);
    tree->shiftOrigin({1000.0, 0.0, 0.0});
    tree->restore(state);
    tree->shiftOrigin({64.0, 0.0, 32.0});
    expectPlace(first - math::Vec3{64.0F, 0.0F, 32.0F});
}

} // namespace haylen::nodes3d
