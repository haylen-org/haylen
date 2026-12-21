#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/plugins/Nodes3DPlugin.hpp"
#include "support/EngineFixture.hpp"
#include "support/SpinnerComponent3D.hpp"
#include "support/TestApplication.hpp"

namespace haylen::nodes3d {

class Component3DTest : public ::testing::Test {
  protected:
    // A type whose components hold what their options do not carry: a resource that many components share, and the number of updates each one ran. It copies both to a clone.
    class CounterComponent3D final : public nodes::ComponentType {
      public:
        class Pool final : public nodes::ComponentPool {
          public:
            struct Counter {
                std::string label{};
                std::shared_ptr<const std::string> resource{};
                int runs = 0;
            };

            void add(const Node3D&, const core::Json& options) override {
                counters.push_back({.label = options.value("label", std::string())});
            }
            void remove(std::size_t index) override {
                counters[index] = counters.back();
                counters.pop_back();
            }
            [[nodiscard]] core::Json get(std::size_t index, std::string_view property) const override {
                return save(index).at(std::string(property));
            }
            void set(std::size_t index, std::string_view, const core::Json& value) override {
                counters[index].label = value.get<std::string>();
            }
            [[nodiscard]] core::Json save(std::size_t index) const override {
                return {{"label", counters[index].label}};
            }
            void copy(std::size_t index, const Node3D&) override {
                counters.push_back(counters[index]);
            }
            void run(Phase, const Batch& batch) override {
                for (std::size_t index = 0; index < batch.nodes.size(); ++index) {
                    counters[index].runs += batch.active[index];
                }
            }

            std::vector<Counter> counters;
        };

        [[nodiscard]] std::string_view getName() const noexcept override {
            return "counter";
        }
        [[nodiscard]] std::span<const Phase> getPhases() const noexcept override {
            return kPhases;
        }
        [[nodiscard]] std::span<const Property> getProperties() const noexcept override {
            return properties;
        }
        [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(NodeTree3D&) const override {
            return std::make_unique<Pool>();
        }

      private:
        static constexpr std::array<Phase, 1> kPhases{Phase::Update};
        std::array<Property, 1> properties{Property{.name = "label", .kind = Kind::String, .defaultValue = "", .description = "A name for the counter."}};
    };

    // The state of the counter of a node, which its typed handle would read the same way.
    static CounterComponent3D::Pool::Counter& counterOf(const Node3D& node, const nodes::ComponentType& type) {
        const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, type);
        return static_cast<CounterComponent3D::Pool&>(place.pool).counters[place.index];
    }

    static void expectTurned(const Node3D& node, float angle) {
        EXPECT_TRUE(math::Quat::approximately(node.getRotation(), math::Quat::fromAxisAngle(math::Vec3::up(), angle), 1e-4F)) << node.getName();
    }

    std::shared_ptr<const nodes::ComponentType> spinner = std::make_shared<test::SpinnerComponent3D>();
};

TEST_F(Component3DTest, RegistersEachTypeOnceByName) {
    nodes::ComponentTypes registry;
    registry.add(spinner);
    EXPECT_EQ(registry.find("spinner"), spinner);
    EXPECT_EQ(registry.find("missing"), nullptr);
    EXPECT_THROW(registry.add(std::make_shared<test::SpinnerComponent3D>()), std::invalid_argument);
    EXPECT_EQ(registry.getTypes().size(), 1U);
    EXPECT_TRUE(spinner->runsIn(nodes::ComponentType::Phase::Update));
    EXPECT_FALSE(spinner->runsIn(nodes::ComponentType::Phase::LateUpdate));
    ASSERT_NE(spinner->findProperty("axis"), nullptr);
    EXPECT_EQ(spinner->findProperty("axis")->kind, nodes::ComponentType::Kind::Vec3);
}

TEST_F(Component3DTest, RunsComponentsInBulkAndRestsThemWhileTheirNodeIsOff) {
    const std::shared_ptr<NodeTree3D> tree = NodeTree3D::create();
    Node3D group = tree->add({.name = "group"});
    const Node3D fast = group.add({.name = "fast"});
    const Node3D slow = group.add({.name = "slow"});
    const Node3D bare = tree->add({.name = "bare"});
    nodes::Component fastSpin = fast.addComponent(spinner, {{"speed", 2.0F}});
    (void)slow.addComponent(spinner);
    EXPECT_THROW((void)fast.addComponent(spinner), std::invalid_argument);
    EXPECT_THROW((void)bare.addComponent(spinner, {{"speed", "fast"}}), std::invalid_argument);
    EXPECT_FALSE(bare.findComponent(spinner).isValid());
    EXPECT_EQ(tree->getComponents().size(), 2U);

    tree->getComponents().run(nodes::ComponentType::Phase::Update, 0.5F);
    tree->getComponents().run(nodes::ComponentType::Phase::LateUpdate, 0.5F);
    expectTurned(fast, 1.0F);
    expectTurned(slow, 0.5F);

    // The components of a node that is off rest, and wake when it turns on again.
    group.setEnabled(false);
    tree->getComponents().run(nodes::ComponentType::Phase::Update, 0.5F);
    expectTurned(fast, 1.0F);
    group.setEnabled(true);
    fastSpin.set("speed", 4.0F);
    EXPECT_EQ(fastSpin.get("speed"), 4.0F);
    tree->getComponents().run(nodes::ComponentType::Phase::Update, 0.25F);
    expectTurned(fast, 2.0F);
    expectTurned(slow, 0.75F);
    EXPECT_THROW(fastSpin.set("axis", 1), std::invalid_argument);
}

TEST_F(Component3DTest, GoesWithItsNodeAndCopiesWithAClone) {
    const std::shared_ptr<NodeTree3D> tree = NodeTree3D::create();
    Node3D first = tree->add({.name = "first"});
    Node3D second = tree->add({.name = "second"});
    (void)first.addComponent(spinner, {{"speed", 3.0F}, {"axis", {1.0F, 0.0F, 0.0F}}});
    (void)second.addComponent(spinner);

    // The last component takes the place of one that goes, and keeps its own state.
    first.destroy();
    EXPECT_EQ(tree->getComponents().size(), 1U);
    EXPECT_EQ(second.findComponent(spinner).get("speed"), 1.0F);

    Node3D third = tree->add({.name = "third"});
    (void)third.addComponent(spinner, {{"speed", 5.0F}});
    const Node3D copy = third.clone();
    EXPECT_EQ(copy.findComponent(spinner).get("speed"), 5.0F);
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
    const std::shared_ptr<const nodes::ComponentType> counter = std::make_shared<CounterComponent3D>();
    const std::shared_ptr<NodeTree3D> tree = NodeTree3D::create();
    Node3D crate = tree->add({.name = "crate"});
    const Node3D lid = crate.add({.name = "lid"});
    (void)crate.addComponent(counter, {{"label", "crate"}});
    (void)lid.addComponent(spinner, {{"speed", 2.0F}});
    const auto resource = std::make_shared<const std::string>("wood");
    counterOf(crate, *counter).resource = resource;
    tree->getComponents().run(nodes::ComponentType::Phase::Update, 0.1F);
    tree->getComponents().run(nodes::ComponentType::Phase::Update, 0.1F);
    EXPECT_THROW((void)tree->getComponents().locate(lid, *counter), std::invalid_argument);

    // The clone shares the resource and keeps the count, while the spinner of the lid copies from its options as every type does by default.
    const Node3D copy = crate.clone();
    const CounterComponent3D::Pool::Counter& copied = counterOf(copy, *counter);
    EXPECT_EQ(copied.label, "crate");
    EXPECT_EQ(copied.resource, resource);
    EXPECT_EQ(copied.runs, 2);
    EXPECT_EQ(copy.find("lid").findComponent(spinner).get("speed"), 2.0F);

    // Each copy goes on with its own state.
    crate.setEnabled(false);
    tree->getComponents().run(nodes::ComponentType::Phase::Update, 0.1F);
    EXPECT_EQ(counterOf(crate, *counter).runs, 2);
    EXPECT_EQ(counterOf(copy, *counter).runs, 3);
}

TEST_F(Component3DTest, RunsInThePhasesOfThePluginByTheProcessModeOfTheTree) {
    // clang-format off
    test::EngineFixture app{{}, std::make_unique<test::TestApplication>([this](core::Engine& engine) {
        engine.getService<plugins::Nodes3DPlugin>().getComponentTypes().add(spinner);
    })};
    // clang-format on
    plugins::Nodes3DPlugin& plugin = app.engine().getService<plugins::Nodes3DPlugin>();
    const std::shared_ptr<NodeTree3D> tree = plugin.createTree();
    const Node3D node = tree->add({.name = "wheel"});
    const Node3D child = node.add({.position = {1.0F, 0.0F, 0.0F}});
    (void)node.addComponent(plugin.getComponentTypes().find("spinner"), {{"speed", 6.0F}});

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
