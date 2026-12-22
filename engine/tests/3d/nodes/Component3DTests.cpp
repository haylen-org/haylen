#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/EngineFixture.hpp"
#include "support/SpinnerComponent3D.hpp"
#include "support/TestApplication.hpp"

namespace haylen::nodes3d {

class Component3DTest : public ::testing::Test {
  protected:
    // A type whose components hold what their options do not carry: a resource that many components share, and the number of updates each one ran. It copies both to a clone. Its name and its group are those it is made with.
    class CounterComponent3D final : public nodes::ComponentType {
      public:
        struct Counter {
            std::string label{};
            std::shared_ptr<const std::string> resource{};
            int runs = 0;

            static void describe(core::TypeBuilder<Counter>& type) {
                type.name("CounterComponent3D");
                type.field<&Counter::label>("label", {.flags = {.serialize = true}});
            }
        };

        class Pool final : public nodes::ComponentPool {
          public:
            explicit Pool(const CounterComponent3D& counterType) noexcept : ComponentPool(counterType) {}

            [[nodiscard]] std::size_t size() const noexcept override {
                return counters.size();
            }
            void add(const nodes::Node&) override {
                counters.emplace_back();
            }
            void remove(std::size_t index) override {
                counters[index] = counters.back();
                counters.pop_back();
            }
            [[nodiscard]] void* getValues(std::size_t index) noexcept override {
                return &counters[index];
            }
            [[nodiscard]] const void* getValues(std::size_t index) const noexcept override {
                return &counters[index];
            }
            void copy(std::size_t index, const nodes::Node&) override {
                counters.push_back(counters[index]);
            }
            void run(nodes::Phase, const Batch& batch) override {
                for (std::size_t index = 0; index < batch.nodes.size(); ++index) {
                    counters[index].runs += batch.active[index];
                }
            }

            std::vector<Counter> counters;
        };

        explicit CounterComponent3D(core::TypeRegistry& registry, std::string typeName = "counter", std::string typeGroup = {}) : ComponentType(registry.add<Counter>()), name(std::move(typeName)), group(std::move(typeGroup)) {}

        [[nodiscard]] std::string_view getName() const noexcept override {
            return name;
        }
        [[nodiscard]] std::string_view getGroup() const noexcept override {
            return group;
        }
        [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
            return kPhases;
        }
        [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
            return kDimensions;
        }
        [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree&) const override {
            return std::make_unique<Pool>(*this);
        }

      private:
        static constexpr std::array<nodes::Phase, 1> kPhases{nodes::Phase::Update};
        static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::ThreeD};

        std::string name;
        std::string group;
    };

    // The state of the counter of a node, which its typed handle would read the same way.
    static CounterComponent3D::Counter& counterOf(const Node3D& node, const nodes::ComponentType& type) {
        const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, type);
        return static_cast<CounterComponent3D::Pool&>(place.pool).counters[place.index];
    }

    static void expectTurned(const Node3D& node, float angle) {
        EXPECT_TRUE(math::Quat::approximately(node.getRotation(), math::Quat::fromAxisAngle(math::Vec3::up(), angle), 1e-4F)) << node.getName();
    }

    core::TypeRegistry types;
    std::shared_ptr<const nodes::ComponentType> spinner = std::make_shared<test::SpinnerComponent3D>(types);
};

TEST_F(Component3DTest, RegistersEachTypeOnceByName) {
    nodes::ComponentTypes registry;
    registry.add(spinner);
    EXPECT_EQ(registry.find("spinner"), spinner);
    EXPECT_EQ(registry.find("missing"), nullptr);
    core::TypeRegistry otherTypes;
    EXPECT_THROW(registry.add(std::make_shared<test::SpinnerComponent3D>(otherTypes)), std::invalid_argument);
    EXPECT_EQ(registry.getTypes().size(), 1U);
    EXPECT_TRUE(spinner->runsIn(nodes::Phase::Update));
    EXPECT_FALSE(spinner->runsIn(nodes::Phase::LateUpdate));
    ASSERT_NE(spinner->getValues().findProperty("axis"), nullptr);
    EXPECT_EQ(spinner->getValues().findProperty("axis")->getKind(), core::Variant::Kind::Vec3);
}

TEST_F(Component3DTest, KeepsOneComponentOfAGroupOnANode) {
    core::TypeRegistry otherTypes;
    const auto lamp = std::make_shared<CounterComponent3D>(types, "lamp", "shown");
    const auto torch = std::make_shared<CounterComponent3D>(otherTypes, "torch", "shown");
    const std::shared_ptr<NodeTree3D> tree = NodeTree3D::create();
    Node3D post = tree->add({.name = "post"});
    post.addComponent(lamp);
    EXPECT_THROW(post.addComponent(torch), std::invalid_argument);
    post.addComponent(spinner);

    // A part that walks the nodes reads the component of each node by the index of the node.
    nodes::ComponentStore& store = tree->getComponents();
    ASSERT_EQ(store.getColumnCount(), 2U);
    const nodes::ComponentStore::Column column = store.getColumn(0);
    EXPECT_EQ(&column.pool.getType(), lamp.get());
    ASSERT_GT(column.indices.size(), post.getIndex());
    EXPECT_EQ(column.indices[post.getIndex()], 0U);

    post.findComponent(lamp).remove();
    post.addComponent(torch);
    EXPECT_TRUE(post.findComponent(torch).isValid());
}

TEST_F(Component3DTest, RunsComponentsInBulkAndRestsThemWhileTheirNodeIsOff) {
    const std::shared_ptr<NodeTree3D> tree = NodeTree3D::create();
    Node3D group = tree->add({.name = "group"});
    const Node3D fast = group.add({.name = "fast"});
    const Node3D slow = group.add({.name = "slow"});
    const Node3D bare = tree->add({.name = "bare"});
    nodes::Component fastSpin = fast.addComponent(spinner, {{"speed", 2.0F}});
    static_cast<void>(slow.addComponent(spinner));
    EXPECT_THROW(static_cast<void>(fast.addComponent(spinner)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(bare.addComponent(spinner, {{"speed", "fast"}})), std::invalid_argument);
    EXPECT_FALSE(bare.findComponent(spinner).isValid());
    EXPECT_EQ(tree->getComponents().size(), 2U);

    tree->getComponents().run(nodes::Phase::Update, 0.5F);
    tree->getComponents().run(nodes::Phase::LateUpdate, 0.5F);
    expectTurned(fast, 1.0F);
    expectTurned(slow, 0.5F);

    // The components of a node that is off rest, and wake when it turns on again.
    group.setEnabled(false);
    tree->getComponents().run(nodes::Phase::Update, 0.5F);
    expectTurned(fast, 1.0F);
    group.setEnabled(true);
    fastSpin.set("speed", core::Variant::fromNumber(4.0));
    EXPECT_EQ(fastSpin.get("speed").getNumber(), 4.0);
    tree->getComponents().run(nodes::Phase::Update, 0.25F);
    expectTurned(fast, 2.0F);
    expectTurned(slow, 0.75F);
    EXPECT_THROW(fastSpin.set("axis", core::Variant::fromInteger(1)), std::invalid_argument);
}

TEST_F(Component3DTest, GoesWithItsNodeAndCopiesWithAClone) {
    const std::shared_ptr<NodeTree3D> tree = NodeTree3D::create();
    Node3D first = tree->add({.name = "first"});
    Node3D second = tree->add({.name = "second"});
    static_cast<void>(first.addComponent(spinner, {{"speed", 3.0F}, {"axis", {1.0F, 0.0F, 0.0F}}}));
    static_cast<void>(second.addComponent(spinner));

    // The last component takes the place of one that goes, and keeps its own state.
    first.destroy();
    EXPECT_EQ(tree->getComponents().size(), 1U);
    EXPECT_EQ(second.findComponent(spinner).get("speed").getNumber(), 1.0);

    Node3D third = tree->add({.name = "third"});
    static_cast<void>(third.addComponent(spinner, {{"speed", 5.0F}}));
    const Node3D copy = third.clone();
    EXPECT_EQ(copy.findComponent(spinner).get("speed").getNumber(), 5.0);
    EXPECT_EQ(tree->getComponents().size(), 3U);

    // A node saves its components by type, and another node loads them through a registry.
    const core::Json saved = tree->getComponents().save(third);
    EXPECT_EQ(saved, (core::Json{{"spinner", {{"speed", 5.0F}, {"axis", {0.0F, 1.0F, 0.0F}}}}}));
    nodes::ComponentTypes registry;
    registry.add(spinner);
    const Node3D loaded = tree->add({.name = "loaded"});
    tree->getComponents().load(loaded, saved, registry);
    EXPECT_EQ(loaded.getComponents().size(), 1U);
    EXPECT_THROW(tree->getComponents().load(tree->add({}), {{"missing", core::Json::object()}}, registry), std::invalid_argument);

    nodes::Component removed = copy.findComponent(spinner);
    removed.remove();
    EXPECT_FALSE(removed.isValid());
    EXPECT_EQ(tree->getComponents().size(), 3U);
}

TEST_F(Component3DTest, CopiesTheStateThatATypeKeepsBesideItsOptionsToAClone) {
    const std::shared_ptr<const nodes::ComponentType> counter = std::make_shared<CounterComponent3D>(types);
    const std::shared_ptr<NodeTree3D> tree = NodeTree3D::create();
    Node3D crate = tree->add({.name = "crate"});
    const Node3D lid = crate.add({.name = "lid"});
    static_cast<void>(crate.addComponent(counter, {{"label", "crate"}}));
    static_cast<void>(lid.addComponent(spinner, {{"speed", 2.0F}}));
    const auto resource = std::make_shared<const std::string>("wood");
    counterOf(crate, *counter).resource = resource;
    tree->getComponents().run(nodes::Phase::Update, 0.1F);
    tree->getComponents().run(nodes::Phase::Update, 0.1F);
    EXPECT_THROW(static_cast<void>(tree->getComponents().locate(lid, *counter)), std::invalid_argument);

    // The clone shares the resource and keeps the count, while the spinner of the lid copies from its options as every type does by default.
    const Node3D copy = crate.clone();
    const CounterComponent3D::Counter& copied = counterOf(copy, *counter);
    EXPECT_EQ(copied.label, "crate");
    EXPECT_EQ(copied.resource, resource);
    EXPECT_EQ(copied.runs, 2);
    EXPECT_EQ(copy.find("lid").findComponent(spinner).get("speed").getNumber(), 2.0);

    // Each copy goes on with its own state.
    crate.setEnabled(false);
    tree->getComponents().run(nodes::Phase::Update, 0.1F);
    EXPECT_EQ(counterOf(crate, *counter).runs, 2);
    EXPECT_EQ(counterOf(copy, *counter).runs, 3);
}

TEST_F(Component3DTest, RunsInThePhasesOfThePluginByTheProcessModeOfTheTree) {
    // clang-format off
    test::EngineFixture app{{}, std::make_unique<test::TestApplication>([](core::Engine& engine) {
        engine.getService<nodes::NodesPlugin>().getComponentTypes().add(std::make_shared<test::SpinnerComponent3D>(engine.getTypes()));
    })};
    // clang-format on
    nodes::NodesPlugin& plugin = app.engine().getService<nodes::NodesPlugin>();
    const std::shared_ptr<nodes::World> world = plugin.createWorld();
    const std::shared_ptr<NodeTree3D> tree = world->getTree<NodeTree3D>();
    const Node3D node = tree->add({.name = "wheel"});
    const Node3D child = node.add({.position = {1.0F, 0.0F, 0.0F}});
    static_cast<void>(node.addComponent(plugin.getComponentTypes().find("spinner"), {{"speed", 6.0F}}));

    app.frames(3, 1.0 / 60.0);
    expectTurned(node, 0.3F);

    // The late update of the plugin brings the tree up to date before anything draws.
    EXPECT_EQ(tree->getUpdatedCount(), 2U);

    app.engine().setPaused(true);
    app.frames(3, 1.0 / 60.0);
    expectTurned(node, 0.3F);
    tree->setProcessMode(core::ProcessMode::Always);
    app.frames(3, 1.0 / 60.0);
    expectTurned(node, 0.6F);
    EXPECT_TRUE(child.isWorldEnabled());
}

} // namespace haylen::nodes3d
