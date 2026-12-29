#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/nodes/OriginShift3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/StatePart.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "support/AllocationTracker.hpp"
#include "support/SpinnerComponent3D.hpp"

namespace haylen::nodes3d {

class NodeTree3DTest : public ::testing::Test {
  protected:
    static constexpr float kTolerance = 1e-4F;

    // A turn of 120 degrees around no axis of the space and no diagonal of it, so no mirror leaves it as it is.
    static constexpr math::Quat kUneven{0.1F, 0.5F, 0.7F, 0.5F};

    static constexpr float kNothing = std::numeric_limits<float>::quiet_NaN();
    static constexpr float kEndless = std::numeric_limits<float>::infinity();

    [[nodiscard]] static std::string refusalOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return "";
    }

    // The signs of a scale, a minus on x, y and z for each of the three bits.
    [[nodiscard]] static math::Vec3 mirror(int bits) {
        return {(bits & 1) != 0 ? -1.0F : 1.0F, (bits & 2) != 0 ? -1.0F : 1.0F, (bits & 4) != 0 ? -1.0F : 1.0F};
    }

    [[nodiscard]] static math::Quat turn(math::Vec3 axis, float angle) {
        return math::Quat::fromAxisAngle(axis, angle);
    }

    static void expectNear(math::Vec3 actual, math::Vec3 expected) {
        EXPECT_TRUE(math::Vec3::approximately(actual, expected, kTolerance)) << actual.x << " " << actual.y << " " << actual.z << " against " << expected.x << " " << expected.y << " " << expected.z;
    }

    static void expectNear(const math::Mat4& actual, const math::Mat4& expected) {
        EXPECT_TRUE(math::Mat4::approximately(actual, expected, kTolerance));
    }

    static void expectNear(const math::Quat& actual, const math::Quat& expected) {
        EXPECT_TRUE(math::Quat::approximately(actual, expected, kTolerance)) << actual.x << " " << actual.y << " " << actual.z << " " << actual.w;
    }

    // Builds `roots` roots with `children` children each, every child turned a little, and brings the tree up to date.
    [[nodiscard]] static std::vector<Node3D> grow(NodeTree3D& tree, int roots, int children) {
        std::vector<Node3D> made;
        for (int root = 0; root < roots; ++root) {
            made.push_back(tree.add({.position = {static_cast<float>(root), 0.0F, 0.0F}}));
            for (int child = 0; child < children; ++child) {
                static_cast<void>(made.back().add({.position = {0.0F, static_cast<float>(child), 0.0F}, .rotation = turn(math::Vec3::up(), 0.1F)}));
            }
        }

        tree.update();
        return made;
    }

    // Turns every root on even frames and one root in a hundred on odd frames, then updates.
    static void turnRoots(NodeTree3D& tree, const std::vector<Node3D>& roots, int frame) {
        const std::size_t stride = frame % 2 == 0 ? std::size_t{1} : std::size_t{100};
        for (std::size_t root = static_cast<std::size_t>(frame) % stride; root < roots.size(); root += stride) {
            Node3D turned = roots[root];
            turned.setRotation(turn(math::Vec3::up(), static_cast<float>(frame) * 0.01F));
        }

        tree.update();
    }

    // A tree that plays the steps of a simulation, for the tests of its snapshots: a base with an arm that spins, and a crate. The command of step 3 moves the arm when it arrives in time, step 4 adds a node that spins under the base, and step 6 destroys the crate, moves the arm to the roots and turns the base off.
    class Simulation final {
      public:
        static constexpr float kStep = 1.0F / 60.0F;

        explicit Simulation(std::shared_ptr<const nodes::ComponentType> spinnerType) : spinner(std::move(spinnerType)) {
            base = tree->add({.name = "base", .tags = {"ground"}});
            arm = base.add({.name = "arm", .position = {0.0F, 1.0F, 0.0F}});
            static_cast<void>(arm.addComponent(spinner, {{"speed", 2.0}}));
            crate = tree->add({.name = "crate", .data = {{"coins", 3}}});
            static_cast<void>(crate.addComponent(spinner, {{"speed", 0.5}}));
        }

        void play(std::uint64_t step, bool command) {
            if (step == 3 && command) {
                arm.setPosition({1.0F, 1.0F, 0.0F});
            }

            if (step == 4) {
                const Node3D node = base.add({.name = "made", .tags = {"spawned"}});
                static_cast<void>(node.addComponent(spinner, {{"speed", 3.0}}));
                made = node.getKey();
            }

            if (step == 6) {
                crate.destroy();
                arm.setParent({});
                base.setEnabled(false);
            }

            tree->getComponents().run(nodes::Phase::Update, kStep);
            tree->update();
        }

        std::shared_ptr<NodeTree3D> tree = NodeTree3D::create();
        Node3D base;
        Node3D arm;
        Node3D crate;
        std::uint64_t made = 0;

      private:
        std::shared_ptr<const nodes::ComponentType> spinner;
    };

    core::JobSystem jobs{[](const std::string& error) { FAIL() << error; }};
    core::TypeRegistry types;
    std::shared_ptr<const nodes::ComponentType> spinner = std::make_shared<test::SpinnerComponent3D>(types);
};

TEST_F(NodeTree3DTest, ComposesNestedTransformsLikeTheProductOfTheirMatrices) {
    const std::shared_ptr<NodeTree3D> tree = NodeTree3D::create();
    Node3D tank = tree->add({.name = "tank", .position = {10.0F, 0.0F, -4.0F}, .rotation = turn(math::Vec3::up(), 0.5F), .scale = {2.0F, 1.0F, 3.0F}});
    const Node3D turret = tank.add({.name = "turret", .position = {0.0F, 1.5F, 0.0F}, .rotation = turn(math::Vec3::right(), -0.25F), .scale = {0.5F, 0.5F, 0.5F}});
    const Node3D barrel = turret.add({.name = "barrel", .position = {0.0F, 0.0F, -2.0F}, .rotation = turn({0.0F, 0.0F, 1.0F}, 0.1F)});

    // The parent scales its axes differently and its child turns, so only the product of the matrices places the barrel exactly.
    const math::Mat4 expected = math::Mat4::compose({10.0F, 0.0F, -4.0F}, turn(math::Vec3::up(), 0.5F), {2.0F, 1.0F, 3.0F}) * math::Mat4::compose({0.0F, 1.5F, 0.0F}, turn(math::Vec3::right(), -0.25F), {0.5F, 0.5F, 0.5F}) * math::Mat4::compose({0.0F, 0.0F, -2.0F}, turn({0.0F, 0.0F, 1.0F}, 0.1F), {1.0F, 1.0F, 1.0F});
    expectNear(barrel.getWorldMatrix(), expected);
    expectNear(barrel.toWorld({1.0F, 2.0F, 3.0F}), expected.apply({1.0F, 2.0F, 3.0F}));
    expectNear(barrel.toLocal(expected.apply({1.0F, 2.0F, 3.0F})), {1.0F, 2.0F, 3.0F});
    expectNear(barrel.getWorldRotation(), turn(math::Vec3::up(), 0.5F) * turn(math::Vec3::right(), -0.25F) * turn({0.0F, 0.0F, 1.0F}, 0.1F));
    expectNear(barrel.getWorldScale(), {1.0F, 0.5F, 1.5F});
    EXPECT_EQ(barrel.getPath(), "tank/turret/barrel");
    EXPECT_EQ(tree->find("tank/turret/barrel"), barrel);
    EXPECT_EQ(tank.find("turret"), turret);
    EXPECT_FALSE(tree->find("tank/missing").isValid());

    // A read after a change sees the change at once, without an update.
    tank.setPosition({});
    tank.setRotation({});
    tank.setScale({1.0F, 1.0F, 1.0F});
    expectNear(barrel.getWorldPosition(), turret.getPosition() + turn(math::Vec3::right(), -0.25F).rotate(math::Vec3{0.0F, 0.0F, -2.0F} * 0.5F));
}

TEST_F(NodeTree3DTest, RefusesACycleAndKeepsTheTopology) {
    const std::shared_ptr<NodeTree3D> tree = NodeTree3D::create();
    Node3D root = tree->add({.name = "root"});
    const Node3D middle = root.add({.name = "middle", .position = {1.0F, 0.0F, 0.0F}});
    Node3D leaf = middle.add({.name = "leaf", .position = {0.0F, 1.0F, 0.0F}});

    EXPECT_THROW(root.setParent(leaf), std::invalid_argument);
    EXPECT_THROW(root.setParent(root), std::invalid_argument);
    EXPECT_THROW(root.setParent(leaf, true), std::invalid_argument);
    EXPECT_FALSE(root.getParent().isValid());
    EXPECT_EQ(leaf.getParent(), middle);
    EXPECT_EQ(root.getChildren(), std::vector<Node3D>{middle});
    EXPECT_EQ(tree->getRoots(), std::vector<Node3D>{root});
    expectNear(leaf.getWorldPosition(), {1.0F, 1.0F, 0.0F});

    // A legal move after the refusals still works, and the moved node keeps its local transform.
    leaf.setParent(root);
    EXPECT_EQ(root.getChildCount(), 2U);
    expectNear(leaf.getWorldPosition(), {0.0F, 1.0F, 0.0F});
}

TEST_F(NodeTree3DTest, RefusesAStaleHandleAfterItsSlotIsReused) {
    const std::shared_ptr<NodeTree3D> tree = NodeTree3D::create();
    Node3D old = tree->add({.name = "old"});
    const std::uint64_t key = old.getKey();
    old.destroy();
    const Node3D fresh = tree->add({.name = "fresh"});

    EXPECT_FALSE(old.isValid());
    EXPECT_TRUE(fresh.isValid());
    EXPECT_NE(old, fresh);
    EXPECT_FALSE(tree->findByKey(key).isValid());
    EXPECT_EQ(tree->findByKey(fresh.getKey()), fresh);
    try {
        static_cast<void>(old.getName());
        FAIL() << "A stale handle must throw.";
    } catch (const std::logic_error& error) {
        EXPECT_STREQ(error.what(), "The node was destroyed.");
    }

    const std::shared_ptr<NodeTree3D> other = NodeTree3D::create();
    EXPECT_THROW(static_cast<void>(other->add(fresh, {})), std::logic_error);
    EXPECT_THROW(old.setPosition({1.0F, 0.0F, 0.0F}), std::logic_error);
}

TEST_F(NodeTree3DTest, RecomputesOnlyTheSubtreeOfADeepChange) {
    const std::shared_ptr<NodeTree3D> tree = NodeTree3D::create();

    // Ten roots of a hundred nodes each: a chain of ten under each root, and nine leaves under each link of the chain.
    std::vector<Node3D> links;
    for (int root = 0; root < 10; ++root) {
        Node3D parent = tree->add({.position = {static_cast<float>(root) * 10.0F, 0.0F, 0.0F}});
        for (int depth = 0; depth < 9; ++depth) {
            for (int leaf = 0; leaf < 9; ++leaf) {
                static_cast<void>(parent.add({.position = {0.0F, 0.0F, static_cast<float>(leaf)}}));
            }

            parent = parent.add({.position = {0.0F, 1.0F, 0.0F}});
            links.push_back(parent);
        }

        for (int leaf = 0; leaf < 9; ++leaf) {
            static_cast<void>(parent.add({.position = {0.0F, 0.0F, static_cast<float>(leaf)}}));
        }
    }

    tree->update();
    ASSERT_EQ(tree->size(), 1000U);
    EXPECT_EQ(tree->getUpdatedCount(), 1000U);

    // The sixth link of the fourth root holds its leaves and the three links under it, each with its leaves: 4 links and 36 leaves.
    Node3D deep = links[3 * 9 + 5];
    deep.setX(5.0F);
    tree->update();
    EXPECT_EQ(tree->getUpdatedCount(), 40U);
    expectNear(deep.getWorldPosition(), {35.0F, 6.0F, 0.0F});
    expectNear(links[3 * 9 + 8].getWorldPosition(), {35.0F, 9.0F, 0.0F});
    expectNear(links[2 * 9 + 8].getWorldPosition(), {20.0F, 9.0F, 0.0F});

    // A change inside a changed subtree adds nothing, and a still tree computes nothing.
    deep.setY(2.0F);
    links[3 * 9 + 7].setY(2.0F);
    links[5 * 9].setZ(1.0F);
    tree->update();
    EXPECT_EQ(tree->getUpdatedCount(), 40U + 90U);
    tree->update();
    EXPECT_EQ(tree->getUpdatedCount(), 40U + 90U);
    expectNear(links[3 * 9 + 8].getWorldPosition(), {35.0F, 11.0F, 0.0F});
}

// A gun adds each bullet and reads where it starts in a world of many nodes, which brings the bullet up to date and leaves the rest of the tree to its update.
TEST_F(NodeTree3DTest, ReadsANewNodeWithoutUpdatingTheWholeTree) {
    const std::shared_ptr<NodeTree3D> tree = NodeTree3D::create();
    for (int index = 0; index < 1000; ++index) {
        static_cast<void>(tree->add({.position = {static_cast<float>(index), 0.0F, 0.0F}}));
    }

    Node3D ship = tree->add({.position = {0.0F, 5.0F, 0.0F}});
    Node3D gun = ship.add({.position = {0.0F, 0.0F, 2.0F}});
    tree->update();
    ASSERT_EQ(tree->getUpdatedCount(), 1002U);

    ship.setX(3.0F);
    std::vector<Node3D> bullets;
    for (int index = 0; index < 10; ++index) {
        bullets.push_back(gun.add({.position = {0.0F, 0.0F, static_cast<float>(index)}}));
        expectNear(bullets.back().getWorldPosition(), {3.0F, 5.0F, 2.0F + static_cast<float>(index)});
        bullets.back().setWorldPosition({0.0F, 1.0F, 0.0F});
        expectNear(bullets.back().getWorldPosition(), {0.0F, 1.0F, 0.0F});
    }

    // No read brought the tree up to date, so the count is still the one of the first update.
    EXPECT_EQ(tree->getUpdatedCount(), 1002U);
    tree->update();
    EXPECT_EQ(tree->getUpdatedCount(), 12U);
    expectNear(gun.getWorldPosition(), {3.0F, 5.0F, 2.0F});

    // Reads that computed as many nodes as the tree holds bring all of it up to date, so a loop over the whole tree costs one update.
    ship.setX(4.0F);
    for (int round = 0; round < 1000; ++round) {
        expectNear(gun.getWorldPosition(), {4.0F, 5.0F, 2.0F});
    }

    EXPECT_EQ(tree->getUpdatedCount(), 12U);
    ship.setX(5.0F);
    expectNear(gun.getWorldPosition(), {5.0F, 5.0F, 2.0F});
}

TEST_F(NodeTree3DTest, UpdatesTenThousandNodesWithoutAllocating) {
    const std::shared_ptr<NodeTree3D> tree = NodeTree3D::create();
    const std::vector<Node3D> roots = grow(*tree, 1000, 9);
    ASSERT_EQ(tree->size(), 10000U);

    // The first two frames grow the lists that the updates reuse: every root moved, which scans the order, and one root in a hundred, which sorts the changed nodes.
    turnRoots(*tree, roots, 0);
    turnRoots(*tree, roots, 1);

    const test::AllocationTracker tracker;
    for (int frame = 2; frame < 12; ++frame) {
        turnRoots(*tree, roots, frame);
        tree->update();
    }

    EXPECT_EQ(tracker.getTotal(), 0U);
    expectNear(roots[999].getWorldRotation(), math::Quat::fromAxisAngle(math::Vec3::up(), 0.10F));
}

TEST_F(NodeTree3DTest, UpdatesOnTheJobSystemLikeOneThread) {
    const std::shared_ptr<NodeTree3D> serial = NodeTree3D::create();
    const std::shared_ptr<NodeTree3D> parallel = NodeTree3D::create();

    // One root with a deep subtree, which the job system splits below its root, next to many small roots.
    for (const std::shared_ptr<NodeTree3D>& tree : {serial, parallel}) {
        Node3D big = tree->add({.name = "big"});
        for (int branch = 0; branch < 20; ++branch) {
            Node3D part = big.add({.position = {static_cast<float>(branch), 0.0F, 0.0F}, .rotation = turn(math::Vec3::up(), 0.2F), .scale = {1.0F, 2.0F, 1.0F}});
            for (int leaf = 0; leaf < 500; ++leaf) {
                static_cast<void>(part.add({.position = {0.0F, static_cast<float>(leaf) * 0.01F, 1.0F}, .rotation = turn(math::Vec3::right(), 0.1F)}));
            }
        }

        static_cast<void>(grow(*tree, 200, 20));
    }

    serial->update();
    parallel->update(&jobs);
    EXPECT_EQ(parallel->getUpdatedCount(), serial->getUpdatedCount());

    serial->find("big").setRotation(turn(math::Vec3::up(), 1.0F));
    parallel->find("big").setRotation(turn(math::Vec3::up(), 1.0F));
    serial->update();
    parallel->update(&jobs);
    EXPECT_EQ(parallel->getUpdatedCount(), 10021U);

    std::vector<Node3D> serialNodes{serial->find("big")};
    std::vector<Node3D> parallelNodes{parallel->find("big")};
    for (std::size_t place = 0; place < serialNodes.size(); ++place) {
        EXPECT_EQ(parallelNodes[place].getWorldMatrix(), serialNodes[place].getWorldMatrix());
        for (const Node3D& child : serialNodes[place].getChildren()) {
            serialNodes.push_back(child);
        }

        for (const Node3D& child : parallelNodes[place].getChildren()) {
            parallelNodes.push_back(child);
        }
    }

    EXPECT_EQ(serialNodes.size(), 10021U);
}

TEST_F(NodeTree3DTest, InheritsOnlyTheChosenPartsOfItsParent) {
    const std::shared_ptr<NodeTree3D> tree = NodeTree3D::create();
    const math::Quat quarter = turn(math::Vec3::up(), math::Math::kPi / 2.0F);
    const Node3D parent = tree->add({.position = {10.0F, 0.0F, 0.0F}, .rotation = quarter, .scale = {2.0F, 2.0F, 2.0F}});
    const Node3D placed = parent.add({.position = {1.0F, 0.0F, 0.0F}, .inheritance = {.position = false}});
    const Node3D upright = parent.add({.position = {1.0F, 0.0F, 0.0F}, .inheritance = {.rotation = false}});
    const Node3D unscaled = parent.add({.position = {1.0F, 0.0F, 0.0F}, .scale = {3.0F, 3.0F, 3.0F}, .inheritance = {.scale = false}});
    const Node3D top = parent.add({.position = {1.0F, 2.0F, 3.0F}, .inheritance = {.position = false, .rotation = false, .scale = false}});

    expectNear(placed.getWorldPosition(), {1.0F, 0.0F, 0.0F});
    expectNear(placed.getWorldRotation(), quarter);
    expectNear(placed.getWorldScale(), {2.0F, 2.0F, 2.0F});

    expectNear(upright.getWorldPosition(), {10.0F, 0.0F, -2.0F});
    expectNear(upright.getWorldRotation(), {});
    expectNear(upright.getWorldMatrix().applyVector({1.0F, 0.0F, 0.0F}), {2.0F, 0.0F, 0.0F});

    expectNear(unscaled.getWorldScale(), {3.0F, 3.0F, 3.0F});
    expectNear(unscaled.getWorldMatrix().applyVector({1.0F, 0.0F, 0.0F}), quarter.rotate({3.0F, 0.0F, 0.0F}));

    expectNear(top.getWorldMatrix(), math::Mat4::compose({1.0F, 2.0F, 3.0F}, {}, {1.0F, 1.0F, 1.0F}));
    EXPECT_EQ(top.getParent(), parent);
}

TEST_F(NodeTree3DTest, KeepsItsPlaceInTheWorldUnderANewParentWhenAsked) {
    const std::shared_ptr<NodeTree3D> tree = NodeTree3D::create();
    const Node3D from = tree->add({.position = {5.0F, 0.0F, 0.0F}, .rotation = turn(math::Vec3::up(), 0.7F), .scale = {2.0F, 2.0F, 2.0F}});
    const Node3D to = tree->add({.position = {-3.0F, 4.0F, 1.0F}, .rotation = turn(math::Vec3::right(), -0.4F), .scale = {0.5F, 0.5F, 0.5F}});
    Node3D moving = from.add({.position = {1.0F, 2.0F, 3.0F}, .rotation = turn({0.0F, 0.0F, 1.0F}, 0.3F)});
    const math::Mat4 before = moving.getWorldMatrix();
    const math::Quat rotation = moving.getWorldRotation();

    moving.setParent(to, true);
    EXPECT_EQ(moving.getParent(), to);
    expectNear(moving.getWorldMatrix(), before);
    expectNear(moving.getWorldRotation(), rotation);

    moving.setParent({}, true);
    EXPECT_FALSE(moving.getParent().isValid());
    expectNear(moving.getWorldMatrix(), before);

    // A parent scaled to nothing, or so near to it that the place has no finite numbers there, cannot hold a place in the world, so the move is refused before anything changes.
    for (const float scale : {0.0F, 1e-16F}) {
        const Node3D flat = tree->add({.scale = {scale, scale, scale}});
        EXPECT_THROW(moving.setParent(flat, true), std::invalid_argument);
        EXPECT_FALSE(moving.getParent().isValid());
        EXPECT_EQ(flat.getChildCount(), 0U);
        expectNear(moving.getWorldMatrix(), before);
    }
}

TEST_F(NodeTree3DTest, SetsWorldPlacesAndLooksAtATarget) {
    const std::shared_ptr<NodeTree3D> tree = NodeTree3D::create();
    const Node3D parent = tree->add({.position = {2.0F, 0.0F, 0.0F}, .rotation = turn(math::Vec3::up(), 1.1F), .scale = {3.0F, 3.0F, 3.0F}});
    Node3D child = parent.add({});

    child.setWorldPosition({7.0F, 1.0F, -2.0F});
    expectNear(child.getWorldPosition(), {7.0F, 1.0F, -2.0F});
    child.setWorldRotation(turn(math::Vec3::right(), 0.5F));
    expectNear(child.getWorldRotation(), turn(math::Vec3::right(), 0.5F));

    child.lookAt({7.0F, 1.0F, -12.0F});
    expectNear(child.getWorldMatrix().applyVector(math::Vec3::forward()).getNormalized(), math::Vec3::forward());
    child.lookAt({17.0F, 1.0F, -2.0F});
    expectNear(child.getWorldMatrix().applyVector(math::Vec3::forward()).getNormalized(), math::Vec3::right());
    // A target at the place of the node, which the round trip through the parent places only within rounding, is refused the same on every machine, and one a little away is not.
    EXPECT_THROW(child.lookAt({7.0F, 1.0F, -2.0F}), std::invalid_argument);
    EXPECT_THROW(child.lookAt(child.getWorldPosition() + math::Vec3{1e-6F, 0.0F, 0.0F}), std::invalid_argument);
    child.lookAt(child.getWorldPosition() + math::Vec3{0.0F, 0.0F, -0.1F});
    expectNear(child.getWorldMatrix().applyVector(math::Vec3::forward()).getNormalized(), math::Vec3::forward());
    EXPECT_THROW(child.lookAt({7.0F, 11.0F, -2.0F}), std::invalid_argument);
    EXPECT_THROW(child.setRotation({0.0F, 0.0F, 0.0F, 0.0F}), std::invalid_argument);
}

// Whatever axes a node and its parent mirror, the world parts of the node face where its matrix draws it, and setting what they read moves nothing.
TEST_F(NodeTree3DTest, FacesWhereAMirroredNodeDraws) {
    for (int signs = 0; signs < 64; ++signs) {
        SCOPED_TRACE(signs);
        const std::shared_ptr<NodeTree3D> tree = NodeTree3D::create();
        const Node3D hero = tree->add({.position = {3.0F, -1.0F, 2.0F}, .rotation = kUneven, .scale = mirror(signs & 7) * 2.0F});
        Node3D lamp = hero.add({.position = {0.5F, 1.0F, -2.0F}, .rotation = kUneven * kUneven, .scale = mirror(signs >> 3) * math::Vec3{1.0F, 2.0F, 3.0F}});
        const math::Transform3D own = lamp.getTransform();
        for (const Node3D& node : {hero, lamp}) {
            const math::Mat4 world = node.getWorldMatrix();
            const math::Vec3 scale = node.getWorldScale();
            expectNear(math::Mat4::compose(node.getWorldPosition(), node.getWorldRotation(), scale), world);
            expectNear(node.getWorldRotation().rotate(math::Vec3::forward()), world.applyVector(math::Vec3::forward()).getNormalized());
            expectNear(node.getWorldRotation().rotate(math::Vec3::up()), world.applyVector(math::Vec3::up()).getNormalized());
            EXPECT_TRUE(scale.y > 0.0F && scale.z > 0.0F);
        }

        const math::Mat4 drawn = lamp.getWorldMatrix();
        lamp.setWorldPosition(lamp.getWorldPosition());
        lamp.setWorldRotation(lamp.getWorldRotation());
        expectNear(lamp.getWorldMatrix(), drawn);
        expectNear(lamp.getRotation(), own.rotation);
        EXPECT_EQ(lamp.getScale(), own.scale);

        lamp.lookAt({5.0F, 1.0F, -3.0F});
        expectNear(lamp.getWorldMatrix().applyVector(math::Vec3::forward()).getNormalized(), (math::Vec3{5.0F, 1.0F, -3.0F} - lamp.getWorldPosition()).getNormalized());

        // A lamp that leaves the hero for the world and comes back keeps its place each time.
        const math::Mat4 aimed = lamp.getWorldMatrix();
        lamp.setParent({}, true);
        expectNear(lamp.getWorldMatrix(), aimed);
        lamp.setParent(hero, true);
        expectNear(lamp.getWorldMatrix(), aimed);
    }
}

// A node squashed to nothing on an axis still faces somewhere, so what stands on it, such as a light, keeps a direction.
TEST_F(NodeTree3DTest, KeepsTheDirectionOfAMirroredNodeSquashedFlat) {
    const std::shared_ptr<NodeTree3D> tree = NodeTree3D::create();
    for (const math::Vec3 scale : {math::Vec3{0.0F, -1.0F, 1.0F}, math::Vec3{1.0F, 0.0F, -1.0F}, math::Vec3{-1.0F, -1.0F, 0.0F}, math::Vec3{-0.0F, -0.0F, -0.0F}}) {
        const Node3D flat = tree->add({.rotation = kUneven, .scale = scale});
        for (const Node3D& node : {flat, flat.add({.rotation = kUneven, .scale = {1.0F, -1.0F, 1.0F}})}) {
            EXPECT_NEAR(node.getWorldRotation().getLength(), 1.0F, 1e-6F);
        }
    }
}

TEST_F(NodeTree3DTest, TellsTheListenersOfANodeUntilTheirOwnerGoes) {
    const std::shared_ptr<NodeTree3D> tree = NodeTree3D::create();
    Node3D root = tree->add({.name = "root"});
    Node3D other = tree->add({.name = "other"});
    Node3D child = root.add({.name = "child"});
    const Node3D off = child.add({.name = "off", .enabled = false});
    const Node3D leaf = child.add({.name = "leaf"});

    std::vector<std::string> heard;
    core::LifetimeSource owner;
    for (const nodes::NodeEvent event : {nodes::NodeEvent::ParentChanged, nodes::NodeEvent::ChildAdded, nodes::NodeEvent::ChildRemoved, nodes::NodeEvent::EnabledChanged, nodes::NodeEvent::Destroyed}) {
        for (const Node3D& node : {root, other, child, off, leaf}) {
            // clang-format off
            static_cast<void>(node.on(event, [&heard, event, name = node.getName()](const nodes::Node& subject) {
                heard.push_back(name + " " + std::string(core::EnumNames<nodes::NodeEvent>::name(event)) + " " + subject.getName());
            }, {.owner = owner.getLifetime()}));
            // clang-format on
        }
    }

    child.setParent(other);
    EXPECT_EQ(heard, (std::vector<std::string>{"child parentChanged child", "root childRemoved child", "other childAdded child"}));

    // Turning a parent off tells the nodes it turns off, and not the node that was off already.
    heard.clear();
    other.setEnabled(false);
    EXPECT_EQ(heard, (std::vector<std::string>{"other enabledChanged other", "child enabledChanged child", "leaf enabledChanged leaf"}));
    EXPECT_FALSE(leaf.isWorldEnabled());
    EXPECT_FALSE(leaf.isWorldVisible());

    // Moving out from under the disabled parent turns the subtree on again.
    heard.clear();
    child.setParent(root);
    EXPECT_EQ(heard, (std::vector<std::string>{"child parentChanged child", "other childRemoved child", "root childAdded child", "child enabledChanged child", "leaf enabledChanged leaf"}));
    EXPECT_TRUE(leaf.isWorldEnabled());

    heard.clear();
    child.destroy();
    EXPECT_EQ(heard, (std::vector<std::string>{"child childRemoved off", "off destroyed off", "child childRemoved leaf", "leaf destroyed leaf", "root childRemoved child", "child destroyed child"}));

    // Listeners end with their owner.
    heard.clear();
    owner.end();
    static_cast<void>(root.add({.name = "late"}));
    other.setEnabled(true);
    EXPECT_TRUE(heard.empty());
}

TEST_F(NodeTree3DTest, FindsNodesByTagUntilTheyLeaveIt) {
    const std::shared_ptr<NodeTree3D> tree = NodeTree3D::create();
    Node3D first = tree->add({.name = "first", .tags = {"enemy", "flying"}});
    const Node3D second = tree->add({.name = "second", .tags = {"enemy"}});
    Node3D third = tree->add({.name = "third"});
    third.addTag("enemy");
    third.addTag("enemy");

    EXPECT_EQ(tree->findTagged("enemy").size(), 3U);
    EXPECT_TRUE(first.hasTag("flying"));
    EXPECT_EQ(first.getTags(), (std::vector<std::string>{"enemy", "flying"}));
    EXPECT_TRUE(tree->findTagged("missing").empty());

    first.removeTag("enemy");
    first.removeTag("unknown");
    EXPECT_FALSE(first.hasTag("enemy"));
    third.destroy();
    EXPECT_EQ(tree->findTagged("enemy"), std::vector<Node3D>{second});
    EXPECT_EQ(tree->findTagged("flying"), std::vector<Node3D>{first});
}

TEST_F(NodeTree3DTest, ClonesASubtreeWithItsStateEvenIntoItself) {
    const std::shared_ptr<NodeTree3D> tree = NodeTree3D::create();
    Node3D ship = tree->add({.name = "ship", .position = {1.0F, 2.0F, 3.0F}, .layers = 6, .isStatic = true, .renderOrder = 4, .tags = {"vehicle"}, .data = {{"crew", 3}}});
    Node3D wing = ship.add({.name = "wing", .position = {2.0F, 0.0F, 0.0F}, .visible = false, .inheritance = {.scale = false}});

    std::vector<std::pair<std::string, std::string>> copies;
    tree->cloned.connect([&copies](const nodes::Node& source, const nodes::Node& copy) { copies.emplace_back(source.getPath(), copy.getPath()); });

    const Node3D copy = ship.clone();
    EXPECT_EQ(tree->getRoots().size(), 2U);
    EXPECT_NE(copy, ship);
    EXPECT_EQ(copy.getName(), "ship");
    EXPECT_EQ(copy.getLayers(), 6U);
    EXPECT_TRUE(copy.isStatic());
    EXPECT_EQ(copy.getRenderOrder(), 4);
    EXPECT_EQ(copy.getData()["crew"], 3);
    EXPECT_TRUE(copy.hasTag("vehicle"));
    const Node3D copiedWing = copy.find("wing");
    ASSERT_TRUE(copiedWing.isValid());
    EXPECT_FALSE(copiedWing.isVisible());
    EXPECT_FALSE(copiedWing.getInheritance().scale);
    EXPECT_EQ(copies, (std::vector<std::pair<std::string, std::string>>{{"ship", "ship"}, {"ship/wing", "ship/wing"}}));

    // A copy under a node of the subtree holds the subtree as it was before the copy.
    const Node3D nested = tree->clone(ship, wing);
    EXPECT_EQ(nested.getParent(), wing);
    EXPECT_EQ(nested.getChildCount(), 1U);
    EXPECT_EQ(nested.find("wing").getChildCount(), 0U);
    expectNear(nested.getWorldPosition(), {4.0F, 4.0F, 6.0F});
    EXPECT_EQ(tree->size(), 6U);
}

TEST_F(NodeTree3DTest, MovesAndReadsManyNodesInOneCall) {
    const std::shared_ptr<NodeTree3D> tree = NodeTree3D::create();
    const Node3D parent = tree->add({.position = {0.0F, 10.0F, 0.0F}});
    std::vector<Node3D> nodes{parent.add({}), parent.add({}), tree->add({})};
    const math::Quat quarter = turn(math::Vec3::up(), math::Math::kPi / 2.0F);
    const std::vector<float> values{1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 2.0F, 0.0F, 2.0F, 0.0F, quarter.x, quarter.y, quarter.z, quarter.w, 0.0F, 0.0F, 3.0F, 0.0F, 0.0F, 0.0F, 1.0F};
    tree->writeTransforms(nodes, values);

    std::vector<float> read(nodes.size() * NodeTree3D::kTransformFloats);
    tree->readWorldTransforms(nodes, read);
    EXPECT_FLOAT_EQ(read[0], 1.0F);
    EXPECT_FLOAT_EQ(read[1], 10.0F);
    expectNear(math::Quat{read[3], read[4], read[5], read[6]}, {});
    EXPECT_FLOAT_EQ(read[8], 12.0F);
    expectNear(math::Quat{read[10], read[11], read[12], read[13]}, quarter);
    EXPECT_FLOAT_EQ(read[16], 3.0F);

    // A list with a node that is gone moves no node at all, and neither does a rotation without a length.
    Node3D gone = nodes[2];
    gone.destroy();
    std::vector<float> moved = values;
    moved[0] = 50.0F;
    EXPECT_THROW(tree->writeTransforms(nodes, moved), std::logic_error);
    EXPECT_FLOAT_EQ(nodes[0].getX(), 1.0F);
    nodes.pop_back();
    std::fill(moved.begin() + 10, moved.begin() + 14, 0.0F);
    EXPECT_THROW(tree->writeTransforms(nodes, moved), std::invalid_argument);
    EXPECT_FLOAT_EQ(nodes[0].getX(), 1.0F);
    EXPECT_THROW(tree->readWorldTransforms(nodes, std::span<float>(read).first(13)), std::invalid_argument);
}

// Every way into a node refuses a value that no node can hold where it is written, with the node, the property and the value, and changes nothing.
TEST_F(NodeTree3DTest, RefusesAValueThatNoNodeHoldsWhereItIsWritten) {
    const std::shared_ptr<NodeTree3D> tree = NodeTree3D::create();
    Node3D car = tree->add({.name = "car", .position = {1.0F, 2.0F, 3.0F}, .scale = {1e-6F, 1e-6F, 1e-6F}});
    Node3D wheel = car.add({.name = "wheel", .position = {4.0F, 5.0F, 6.0F}, .scale = {2.0F, 2.0F, 2.0F}});
    const math::Transform3D before = wheel.getTransform();

    struct Refusal {
        std::function<void()> call;
        std::string sentence;
    };
    // clang-format off
    const std::vector<Refusal> refusals{
        {[&] { wheel.setPosition({0.0F, kNothing, 1.5F}); }, "The property \"position\" of the node \"car/wheel\" takes finite numbers, while it was given (0, nan, 1.5)."},
        {[&] { wheel.setX(kEndless); }, "The property \"x\" of the node \"car/wheel\" takes a finite number, while it was given inf."},
        {[&] { wheel.setY(-kEndless); }, "The property \"y\" of the node \"car/wheel\" takes a finite number, while it was given -inf."},
        {[&] { wheel.setZ(kNothing); }, "The property \"z\" of the node \"car/wheel\" takes a finite number, while it was given nan."},
        {[&] { wheel.setRotation({0.0F, 0.0F, 0.0F, 0.0F}); }, "The property \"rotation\" of the node \"car/wheel\" takes a rotation of finite numbers with a length, while it was given (0, 0, 0, 0)."},
        {[&] { wheel.setScale({1.0F, 1.0F, kEndless}); }, "The property \"scale\" of the node \"car/wheel\" takes finite numbers, while it was given (1, 1, inf)."},
        {[&] { wheel.setTransform({.position = {9.0F, 9.0F, 9.0F}, .scale = {kNothing, 1.0F, 1.0F}}); }, "The property \"scale\" of the node \"car/wheel\" takes finite numbers, while it was given (nan, 1, 1)."},
        {[&] { wheel.setWorldPosition({kNothing, 0.0F, 0.0F}); }, "The property \"worldPosition\" of the node \"car/wheel\" takes finite numbers, while it was given (nan, 0, 0)."},
        {[&] { wheel.setWorldPosition({1e38F, 2.0F, 3.0F}); }, "The property \"position\" of the node \"car/wheel\" takes finite numbers, while it was given (inf, 0, 0)."},
        {[&] { wheel.setWorldRotation({kEndless, 0.0F, 0.0F, 1.0F}); }, "The property \"worldRotation\" of the node \"car/wheel\" takes a rotation of finite numbers with a length, while it was given (inf, 0, 0, 1)."},
        {[&] { static_cast<void>(car.add({.name = "door", .scale = {1.0F, kNothing, 1.0F}})); }, "The property \"scale\" of the node \"car/door\" takes finite numbers, while it was given (1, nan, 1)."},
        {[&] { static_cast<void>(tree->add({.name = "boat", .position = {kEndless, 0.0F, 0.0F}})); }, "The property \"position\" of the node \"boat\" takes finite numbers, while it was given (inf, 0, 0)."},
        {[&] { tree->writeTransforms(std::vector{car, wheel}, std::vector{9.0F, 9.0F, 9.0F, 0.0F, 0.0F, 0.0F, 1.0F, 9.0F, 9.0F, kNothing, 0.0F, 0.0F, 0.0F, 1.0F}); }, "The property \"position\" of the node \"car/wheel\" takes finite numbers, while it was given (9, 9, nan)."},
        {[&] { tree->shiftOrigin({1e300, 0.0, 0.0}); }, "The property \"position\" of the node \"car\" takes finite numbers, while it was given (-inf, 2, 3)."},
    };
    // clang-format on
    for (const Refusal& refusal : refusals) {
        EXPECT_EQ(refusalOf(refusal.call), refusal.sentence);
    }

    EXPECT_EQ(wheel.getTransform(), before);
    EXPECT_EQ(car.getPosition(), (math::Vec3{1.0F, 2.0F, 3.0F}));
    EXPECT_EQ(car.getChildCount(), 1U);
    EXPECT_EQ(tree->getRoots().size(), 1U);
    EXPECT_TRUE(tree->getOrigin().isZero());
}

TEST_F(NodeTree3DTest, PassesVisibilityAndTheEnabledStateToDescendants) {
    const std::shared_ptr<NodeTree3D> tree = NodeTree3D::create();
    Node3D root = tree->add({.layers = 0b101U, .frustumCulling = false});
    const Node3D child = root.add({});
    EXPECT_TRUE(child.isWorldVisible());
    EXPECT_EQ(root.getLayers(), 0b101U);
    EXPECT_FALSE(root.hasFrustumCulling());

    root.setVisible(false);
    EXPECT_FALSE(child.isWorldVisible());
    EXPECT_TRUE(child.isWorldEnabled());
    root.setVisible(true);
    root.setEnabled(false);
    EXPECT_FALSE(child.isWorldVisible());
    EXPECT_FALSE(child.isWorldEnabled());
    EXPECT_TRUE(child.isEnabled());
}

// A command that arrives late rolls the tree back to its step, which brings back the crate that went with its key, data and component and takes away the node that came, and the steps that play again reach the hash and the keys of a tree that had the command in time.
TEST_F(NodeTree3DTest, ReplaysALateCommandFromTheSnapshotsToTheHashAndKeysOfATreeThatHadItInTime) {
    Simulation onTime(spinner);
    for (std::uint64_t step = 0; step < 10; ++step) {
        onTime.play(step, true);
    }

    Simulation late(spinner);
    core::StatePart<NodeTree3D> part(*late.tree);
    for (std::uint64_t step = 0; step < 10; ++step) {
        static_cast<void>(part.save(step));
        late.play(step, false);
    }

    const std::uint64_t made = late.made;
    const std::uint64_t crate = late.crate.getKey();
    EXPECT_NE(late.tree->computeStateHash(), onTime.tree->computeStateHash());

    part.restore(3);
    ASSERT_TRUE(late.crate.isValid());
    EXPECT_EQ(late.crate.getKey(), crate);
    EXPECT_EQ(late.crate.getData().at("coins"), 3);
    EXPECT_TRUE(late.crate.findComponent(spinner).isValid());
    EXPECT_FALSE(late.tree->findByKey(made).isValid());
    EXPECT_EQ(late.arm.getParent(), late.base);
    EXPECT_TRUE(late.base.isEnabled());
    EXPECT_EQ(late.tree->size(), 3U);

    std::array<std::uint64_t, 10> hashes{};
    for (std::uint64_t step = 3; step < 10; ++step) {
        hashes[step] = part.save(step);
        late.play(step, true);
    }

    EXPECT_EQ(late.tree->computeStateHash(), onTime.tree->computeStateHash());
    EXPECT_EQ(late.made, made);
    EXPECT_EQ(late.made, onTime.made);
    expectNear(late.arm.getWorldPosition(), onTime.arm.getWorldPosition());
    expectNear(late.arm.getRotation(), onTime.arm.getRotation());
    EXPECT_EQ(late.tree->findTagged("spawned").size(), 1U);

    // A tree whose nodes and components stay the same rolls back and saves again without allocating.
    std::array<std::uint64_t, 10> again{};
    const test::AllocationTracker tracker;
    for (std::uint64_t step = 7; step < 10; ++step) {
        part.restore(step);
        again[step] = part.save(step);
    }

    EXPECT_EQ(tracker.getTotal(), 0U);
    for (std::uint64_t step = 7; step < 10; ++step) {
        EXPECT_EQ(again[step], hashes[step]) << step;
    }

    // A state belongs to the tree that saved it.
    nodes::NodeTree::State state;
    onTime.tree->save(state);
    EXPECT_THROW(NodeTree3D::create()->restore(state), std::invalid_argument);
}

// A ship far from zero shakes no more once the origin stands near it: everything keeps its place in the world while its numbers get small, and what stands under a node moves with that node alone.
TEST_F(NodeTree3DTest, MovesItsOriginWithEveryNodeInItsPlace) {
    const std::shared_ptr<NodeTree3D> tree = NodeTree3D::create();
    const Node3D ship = tree->add({.position = {500000.0F, 4.0F, -250000.0F}, .rotation = turn(math::Vec3::up(), 1.0F)});
    const Node3D mast = tree->add(ship, {.position = {0.0F, 12.0F, 0.5F}});
    const Node3D buoy = tree->add(ship, {.position = {500010.0F, 0.0F, -250000.0F}, .inheritance = {.position = false}});
    std::vector<OriginShift3D> heard;
    static_cast<void>(tree->originShifted.connect([&heard](const OriginShift3D& shift) { heard.push_back(shift); }));

    const math::DVec3 offset{500000.25, 0.0, -250000.0};
    tree->shiftOrigin(offset);
    EXPECT_EQ(tree->getOrigin(), offset);
    expectNear(ship.getPosition(), {-0.25F, 4.0F, 0.0F});
    EXPECT_EQ(mast.getPosition(), (math::Vec3{0.0F, 12.0F, 0.5F}));
    expectNear(mast.getWorldPosition(), ship.toWorld({0.0F, 12.0F, 0.5F}));
    expectNear(buoy.getWorldPosition(), {9.75F, 0.0F, 0.0F});
    EXPECT_NEAR(math::DVec3::distance(tree->toGlobal(ship.getWorldPosition()), {500000.0, 4.0, -250000.0}), 0.0, 1e-4);
    expectNear(tree->toLocal({500001.25, 0.0, -250000.0}), {1.0F, 0.0F, 0.0F});
    ASSERT_EQ(heard.size(), 1U);
    EXPECT_EQ(heard.front().origin, offset);
    EXPECT_EQ(heard.front().offset, offset);
    EXPECT_FALSE(heard.front().restored);
    EXPECT_THROW(tree->shiftOrigin({std::numeric_limits<double>::infinity(), 0.0, 0.0}), std::invalid_argument);
}

// A shift that comes where a position is in use fails before it moves anything.
TEST_F(NodeTree3DTest, RefusesToMoveItsOriginWhileSomethingUsesItsPositions) {
    const std::shared_ptr<NodeTree3D> tree = NodeTree3D::create();
    const Node3D node = tree->add({.position = {100.0F, 0.0F, 0.0F}});
    {
        const NodeTree3D::HeldOrigin held(*tree, "its components run");
        EXPECT_THROW(tree->shiftOrigin({64.0, 0.0, 0.0}), std::logic_error);
    }

    int refused = 0;
    // clang-format off
    static_cast<void>(tree->originShifted.connect([&tree, &refused](const OriginShift3D&) {
        EXPECT_THROW(tree->shiftOrigin({64.0, 0.0, 0.0}), std::logic_error);
        ++refused;
    }));
    // clang-format on
    tree->shiftOrigin({64.0, 0.0, 0.0});
    EXPECT_EQ(refused, 1);
    EXPECT_EQ(node.getPosition().x, 36.0F);
}

// The origin stays while its node is near or gone, and moves by whole steps so a texture that repeats over the world stays in its place.
TEST_F(NodeTree3DTest, KeepsItsOriginNearTheNodeThatItFollows) {
    const std::shared_ptr<NodeTree3D> tree = NodeTree3D::create();
    Node3D walker = tree->add({.position = {90.0F, 0.0F, 0.0F}});
    EXPECT_THROW(tree->followOrigin(walker, {.distance = 8.0F, .step = 16.0F}), std::invalid_argument);
    tree->followOrigin(walker, {.distance = 100.0F, .step = 16.0F});
    tree->followNode();
    EXPECT_TRUE(tree->getOrigin().isZero());

    walker.setPosition({90.0F, 0.0F, -90.0F});
    tree->followNode();
    EXPECT_EQ(tree->getOrigin(), (math::DVec3{96.0, 0.0, -96.0}));
    expectNear(walker.getPosition(), {-6.0F, 0.0F, 6.0F});

    nodes::NodeTree::State state;
    tree->save(state);
    walker.destroy();
    tree->followNode();
    EXPECT_FALSE(tree->getFollowedNode().isValid());
    EXPECT_EQ(tree->getOrigin().x, 96.0);

    tree->restore(state);
    EXPECT_EQ(tree->getFollowedNode(), walker);
    tree->stopFollowingOrigin();
    walker.setPosition({900.0F, 0.0F, 0.0F});
    tree->followNode();
    EXPECT_EQ(tree->getOrigin().x, 96.0);
}

// A game that rolls back over a shift stands where it stood, origin and all, and plays on to the same state.
TEST_F(NodeTree3DTest, RollsBackOverAMoveOfItsOrigin) {
    const std::shared_ptr<NodeTree3D> tree = NodeTree3D::create();
    Node3D car = tree->add({.position = {2000.3F, 0.0F, 0.0F}});
    nodes::NodeTree::State state;
    tree->save(state);
    const std::uint64_t before = tree->computeStateHash();
    OriginShift3D heard;
    static_cast<void>(tree->originShifted.connect([&heard](const OriginShift3D& shift) { heard = shift; }));

    tree->shiftOrigin({1984.0, 0.0, 0.0});
    car.setPosition({17.0F, 0.0F, 0.0F});
    const std::uint64_t after = tree->computeStateHash();
    tree->restore(state);
    EXPECT_TRUE(tree->getOrigin().isZero());
    EXPECT_EQ(car.getWorldPosition().x, 2000.3F);
    EXPECT_EQ(tree->computeStateHash(), before);
    EXPECT_TRUE(heard.restored);
    EXPECT_EQ(heard.offset.x, -1984.0);

    tree->shiftOrigin({1984.0, 0.0, 0.0});
    car.setPosition({17.0F, 0.0F, 0.0F});
    EXPECT_EQ(tree->computeStateHash(), after);
}

} // namespace haylen::nodes3d
