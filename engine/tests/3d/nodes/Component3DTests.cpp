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

#include "haylen/3d/nodes/Component3D.hpp"
#include "haylen/3d/nodes/ComponentPool3D.hpp"
#include "haylen/3d/nodes/ComponentRegistry3D.hpp"
#include "haylen/3d/nodes/ComponentStore3D.hpp"
#include "haylen/3d/nodes/ComponentType3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/plugins/Nodes3DPlugin.hpp"
#include "support/EngineFixture.hpp"
#include "support/SpinnerComponent3D.hpp"
#include "support/TestApplication.hpp"

namespace haylen::nodes3d {

class Component3DTest : public ::testing::Test {
  protected:
    // A type whose components hold what their properties do not carry: a resource that many components share, and the number of updates each one ran. It copies both to a clone.
    class CounterComponent3D final : public ComponentType3D {
      public:
        // The settings of a counter, which its properties describe.
        struct Settings {
            std::string label{};

            static void describe(core::TypeBuilder<Settings>& type) {
                type.name("CounterComponent3D").field<&Settings::label>("label", {.flags = {.serialize = true, .inspect = true}});
            }
        };

        class Pool final : public ComponentPool3D {
          public:
            struct Counter {
                Settings settings{};
                std::shared_ptr<const std::string> resource{};
                int runs = 0;
            };

            using ComponentPool3D::ComponentPool3D;

            void add(const Node3D&, std::span<const Value> values) override {
                Counter counter;
                for (const Value& value : values) {
                    value.property->write(&counter.settings, value.value);
                }

                counters.push_back(std::move(counter));
            }
            void remove(std::size_t index) override {
                counters[index] = counters.back();
                counters.pop_back();
            }
            [[nodiscard]] core::Variant get(std::size_t index, const core::TypeDescriptor::Property& property) const override {
                return property.read(&counters[index].settings);
            }
            void set(std::size_t index, const core::TypeDescriptor::Property& property, const core::Variant& value) override {
                property.write(&counters[index].settings, value);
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

        explicit CounterComponent3D(core::TypeRegistry& types) : ComponentType3D(describe<Settings>(types)) {}

        [[nodiscard]] std::string_view getName() const noexcept override {
            return "counter";
        }
        [[nodiscard]] std::span<const Phase> getPhases() const noexcept override {
            return kPhases;
        }
        [[nodiscard]] std::unique_ptr<ComponentPool3D> createPool(NodeTree3D&) const override {
            return std::make_unique<Pool>(*this);
        }

      private:
        static constexpr std::array<Phase, 1> kPhases{Phase::Update};
    };

    // The state of the counter of a node, which its typed handle would read the same way.
    static CounterComponent3D::Pool::Counter& counterOf(const Node3D& node, const ComponentType3D& type) {
        const ComponentStore3D::Place place = node.getTree().getComponents().locate(node, type);
        return static_cast<CounterComponent3D::Pool&>(place.pool).counters[place.index];
    }

    static void expectTurned(const Node3D& node, float angle) {
        EXPECT_TRUE(math::Quat::approximately(node.getRotation(), math::Quat::fromAxisAngle(math::Vec3::up(), angle), 1e-4F)) << node.getName();
    }

    core::TypeRegistry typeRegistry;
    std::shared_ptr<const ComponentType3D> spinner = std::make_shared<test::SpinnerComponent3D>(typeRegistry);
};

TEST_F(Component3DTest, RegistersEachTypeOnceByName) {
    ComponentRegistry3D registry;
    registry.add(spinner);
    EXPECT_EQ(registry.find("spinner"), spinner);
    EXPECT_EQ(registry.find("missing"), nullptr);
    EXPECT_THROW(registry.add(std::make_shared<test::SpinnerComponent3D>(typeRegistry)), std::invalid_argument);
    EXPECT_EQ(registry.getTypes().size(), 1U);
    EXPECT_TRUE(spinner->runsIn(ComponentType3D::Phase::Update));
    EXPECT_FALSE(spinner->runsIn(ComponentType3D::Phase::LateUpdate));
    EXPECT_EQ(&spinner->getDescriptor(), typeRegistry.find<test::SpinnerComponent3D::Spinner>());
    EXPECT_EQ(spinner->getProperty("axis").getKind(), core::Variant::Kind::Vec3);
    EXPECT_THROW((void)spinner->getProperty("missing"), std::invalid_argument);
}

TEST_F(Component3DTest, RunsComponentsInBulkAndRestsThemWhileTheirNodeIsOff) {
    const std::shared_ptr<NodeTree3D> tree = NodeTree3D::create();
    Node3D group = tree->add({.name = "group"});
    const Node3D fast = group.add({.name = "fast"});
    const Node3D slow = group.add({.name = "slow"});
    const Node3D bare = tree->add({.name = "bare"});
    Component3D fastSpin = fast.addComponent(spinner, {{"speed", 2.0F}});
    (void)slow.addComponent(spinner);
    EXPECT_THROW((void)fast.addComponent(spinner), std::invalid_argument);
    EXPECT_THROW((void)bare.addComponent(spinner, {{"speed", "fast"}}), std::invalid_argument);
    EXPECT_FALSE(bare.findComponent(spinner).isValid());
    EXPECT_EQ(tree->getComponents().size(), 2U);

    tree->getComponents().run(ComponentType3D::Phase::Update, 0.5F);
    tree->getComponents().run(ComponentType3D::Phase::LateUpdate, 0.5F);
    expectTurned(fast, 1.0F);
    expectTurned(slow, 0.5F);

    // The components of a node that is off rest, and wake when it turns on again.
    group.setEnabled(false);
    tree->getComponents().run(ComponentType3D::Phase::Update, 0.5F);
    expectTurned(fast, 1.0F);
    group.setEnabled(true);
    fastSpin.set("speed", core::Variant::fromNumber(4.0));
    EXPECT_EQ(fastSpin.get("speed").to<float>(), 4.0F);
    tree->getComponents().run(ComponentType3D::Phase::Update, 0.25F);
    expectTurned(fast, 2.0F);
    expectTurned(slow, 0.75F);
    EXPECT_THROW(fastSpin.set("axis", core::Variant::fromNumber(1.0)), std::invalid_argument);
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
    EXPECT_EQ(second.findComponent(spinner).get("speed").to<float>(), 1.0F);

    Node3D third = tree->add({.name = "third"});
    (void)third.addComponent(spinner, {{"speed", 5.0F}});
    const Node3D copy = third.clone();
    EXPECT_EQ(copy.findComponent(spinner).get("speed").to<float>(), 5.0F);
    EXPECT_EQ(tree->getComponents().size(), 3U);

    // A node saves its components by type, and another node loads them through a registry.
    const core::Json saved = tree->getComponents().save(third);
    EXPECT_EQ(saved, (core::Json{{"spinner", {{"speed", 5.0F}, {"axis", {0.0F, 1.0F, 0.0F}}}}}));
    ComponentRegistry3D registry;
    registry.add(spinner);
    const Node3D loaded = tree->add({.name = "loaded"});
    tree->getComponents().load(loaded, saved, registry);
    EXPECT_EQ(loaded.getComponents().size(), 1U);
    EXPECT_THROW(tree->getComponents().load(tree->add({}), {{"missing", core::Json::object()}}, registry), std::invalid_argument);

    Component3D removed = copy.findComponent(spinner);
    removed.remove();
    EXPECT_FALSE(removed.isValid());
    EXPECT_EQ(tree->getComponents().size(), 3U);
}

TEST_F(Component3DTest, CopiesTheStateThatATypeKeepsBesideItsOptionsToAClone) {
    const std::shared_ptr<const ComponentType3D> counter = std::make_shared<CounterComponent3D>(typeRegistry);
    const std::shared_ptr<NodeTree3D> tree = NodeTree3D::create();
    Node3D crate = tree->add({.name = "crate"});
    const Node3D lid = crate.add({.name = "lid"});
    (void)crate.addComponent(counter, {{"label", "crate"}});
    (void)lid.addComponent(spinner, {{"speed", 2.0F}});
    const auto resource = std::make_shared<const std::string>("wood");
    counterOf(crate, *counter).resource = resource;
    tree->getComponents().run(ComponentType3D::Phase::Update, 0.1F);
    tree->getComponents().run(ComponentType3D::Phase::Update, 0.1F);
    EXPECT_THROW((void)tree->getComponents().locate(lid, *counter), std::invalid_argument);

    // The clone shares the resource and keeps the count, while the spinner of the lid copies from its options as every type does by default.
    const Node3D copy = crate.clone();
    const CounterComponent3D::Pool::Counter& copied = counterOf(copy, *counter);
    EXPECT_EQ(copied.settings.label, "crate");
    EXPECT_EQ(copied.resource, resource);
    EXPECT_EQ(copied.runs, 2);
    EXPECT_EQ(copy.find("lid").findComponent(spinner).get("speed").to<float>(), 2.0F);

    // Each copy goes on with its own state.
    crate.setEnabled(false);
    tree->getComponents().run(ComponentType3D::Phase::Update, 0.1F);
    EXPECT_EQ(counterOf(crate, *counter).runs, 2);
    EXPECT_EQ(counterOf(copy, *counter).runs, 3);
}

TEST_F(Component3DTest, RunsInThePhasesOfThePluginByTheProcessModeOfTheTree) {
    // clang-format off
    test::EngineFixture app{{}, std::make_unique<test::TestApplication>([this](core::Engine& engine) {
        spinner = std::make_shared<test::SpinnerComponent3D>(engine.getTypes());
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
