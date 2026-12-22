#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <span>
#include <stdexcept>

#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/TypeAccessorsProvider.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentTypeClient.hpp"
#include "haylen/nodes/ComponentTypeProvider.hpp"
#include "haylen/nodes/ComponentTypesClient.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/Phase.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::nodes {

// Plugins of every language add component types to the nodes through `haylen.nodes.ComponentTypes`, whose components hold the values that the plugin makes and move their nodes through the registered type of the nodes.
class ComponentTypesServiceTest : public ::testing::Test {
  protected:
    // The values of one spinner, whose speed is in radians per second.
    struct Spin {
        double speed = 1.0;
    };

    // The accessors of the type `test.Spin`, which read and write the speed of a spinner.
    class SpinAccessors final : public core::TypeAccessorsProvider {
      public:
        [[nodiscard]] const core::Variant& read(HaylenInstance target, std::uint32_t) override {
            value = core::Variant::fromNumber(static_cast<const Spin*>(target.pointer)->speed);
            return value;
        }
        void write(HaylenInstance target, std::uint32_t, const core::Variant& written) override {
            static_cast<Spin*>(target.pointer)->speed = written.getNumber();
        }
        [[nodiscard]] const core::Variant& invoke(HaylenInstance, std::uint32_t, std::span<const HaylenVariant>) override {
            return value;
        }
        [[nodiscard]] bool isValid(HaylenInstance) noexcept override {
            return true;
        }

      private:
        core::Variant value;
    };

    // A component type as a plugin of C writes one: it turns the node of each spinner at its speed, through the property `rotation` of the type `Node2D`, once for every tree.
    class Spinner final : public ComponentTypeProvider {
      public:
        Spinner(core::TypesClient typesClient, std::uint32_t spinType) noexcept : types(typesClient), type(spinType) {}

        [[nodiscard]] HaylenInstance create(const ComponentTypeClient::Component&) override {
            spins.emplace_back();
            return {.type = type, .pointer = &spins.back()};
        }
        void destroy(HaylenInstance) noexcept override {
            ++destroyed;
        }
        void run(Phase, const ComponentTypeClient::Batch& batch) override {
            ++runs;
            for (std::size_t index = 0; index < batch.components.size(); ++index) {
                const HaylenInstance node = batch.nodes[index];
                const std::uint32_t rotation = types.findProperty(node.type, "rotation");
                const double speed = static_cast<const Spin*>(batch.components[index].pointer)->speed;
                const double turned = types.read(node, rotation).getNumber() + speed * batch.seconds;
                types.write(node, rotation, core::Variant::fromNumber(turned));
            }
        }
        [[nodiscard]] bool isAnimating(std::span<const HaylenInstance> components) noexcept override {
            return !components.empty();
        }

        core::TypesClient types;
        std::uint32_t type = 0;
        std::deque<Spin> spins;
        int destroyed = 0;
        int runs = 0;
    };

    // A component type of 3D as a plugin of C writes one: it lifts the node of each component at its speed in meters per second, through the property `position` of the type `Node3D`, once for every tree.
    class Lifter final : public ComponentTypeProvider {
      public:
        Lifter(core::TypesClient typesClient, std::uint32_t spinType) noexcept : types(typesClient), type(spinType) {}

        [[nodiscard]] HaylenInstance create(const ComponentTypeClient::Component&) override {
            spins.emplace_back();
            return {.type = type, .pointer = &spins.back()};
        }
        void destroy(HaylenInstance) noexcept override {
            ++destroyed;
        }
        void run(Phase, const ComponentTypeClient::Batch& batch) override {
            for (std::size_t index = 0; index < batch.components.size(); ++index) {
                const HaylenInstance node = batch.nodes[index];
                const std::uint32_t position = types.findProperty(node.type, "position");
                const float speed = static_cast<float>(static_cast<const Spin*>(batch.components[index].pointer)->speed);
                const math::Vec3 lifted = types.read(node, position).getVec3() + math::Vec3{0.0F, speed * batch.seconds, 0.0F};
                types.write(node, position, core::Variant::fromVec3(lifted));
            }
        }
        [[nodiscard]] bool isAnimating(std::span<const HaylenInstance> components) noexcept override {
            return !components.empty();
        }

        core::TypesClient types;
        std::uint32_t type = 0;
        std::deque<Spin> spins;
        int destroyed = 0;
    };

    void SetUp() override {
        fixture.frames(1);
        types = fixture.engine().getClient<core::TypesClient>();
        lifetimes = fixture.engine().getClient<core::LifetimesClient>();
        componentTypes = fixture.engine().getClient<ComponentTypesClient>();
    }

    // Registers the type of the spinners with the speed as an option of each component.
    [[nodiscard]] std::uint32_t addSpinType() {
        const std::array<std::uint32_t, 1> marks{static_cast<std::uint32_t>(core::TypesClient::Mark::Serialize)};
        const std::array<HaylenCoreTypesProperty, 1> properties{core::TypesClient::Property::toC({.name = "speed", .kind = core::TypesClient::Kind::Number, .access = core::TypesClient::Access::ReadWrite, .marks = marks})};
        return types.add({.name = "test.Spin", .category = core::TypesClient::Category::Object, .properties = properties}, accessors.getClient());
    }

    // The result that a call fails with, or `HAYLEN_RESULT_OK` for a call that worked.
    [[nodiscard]] static HaylenResult resultOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }

    static constexpr std::array<std::uint32_t, 1> kTwoD{2};
    static constexpr std::array<std::uint32_t, 1> kThreeD{3};
    static constexpr std::array<std::uint32_t, 1> kUpdate{static_cast<std::uint32_t>(Phase::Update)};

    test::EngineFixture fixture;
    core::TypesClient types;
    core::LifetimesClient lifetimes;
    ComponentTypesClient componentTypes;
    SpinAccessors accessors;
};

// A 2D component type of a plugin takes its options from the components of a node, turns the node of every component that is on in one call for each tree, keeps an app that redraws on change drawing and leaves with its owner.
TEST_F(ComponentTypesServiceTest, AddsA2DComponentTypeThatTurnsItsNodes) {
    Spinner spinner(types, addSpinType());
    const HaylenOwner owner = lifetimes.create({});
    const HaylenHandle handle = componentTypes.add("spinner2d", {.type = spinner.type, .dimensions = kTwoD, .phases = kUpdate}, spinner.getClient(), owner);

    NodesPlugin& plugin = fixture.engine().getService<NodesPlugin>();
    const std::shared_ptr<World> world = plugin.createWorld();
    const std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    const std::shared_ptr<const ComponentType> type = plugin.getComponentTypes().find("spinner2d");
    ASSERT_NE(type, nullptr);

    nodes2d::Node2D turning = tree->add({});
    nodes2d::Node2D resting = tree->add({});
    Component component = turning.addComponent(type, {{"speed", 2.0}});
    static_cast<void>(resting.addComponent(type));
    resting.setEnabled(false);
    ASSERT_EQ(spinner.spins.size(), 2U);
    EXPECT_DOUBLE_EQ(component.get("speed").getNumber(), 2.0);

    tree->getComponents().run(Phase::Update, 0.5F);
    EXPECT_EQ(spinner.runs, 1);
    EXPECT_FLOAT_EQ(turning.getRotation(), 1.0F);
    EXPECT_FLOAT_EQ(resting.getRotation(), 0.0F);
    EXPECT_TRUE(tree->getComponents().isAnimating());

    component.set("speed", core::Variant::fromNumber(4.0));
    EXPECT_THROW(static_cast<void>(turning.addComponent(type)), std::invalid_argument);
    EXPECT_EQ(component.save()["speed"], 4.0);

    // A 3D node does not take a type of 2D.
    const std::shared_ptr<nodes3d::NodeTree3D> tree3D = world->getTree<nodes3d::NodeTree3D>();
    EXPECT_THROW(static_cast<void>(tree3D->add({}).addComponent(type)), std::invalid_argument);

    lifetimes.end(owner);
    EXPECT_EQ(spinner.destroyed, 2);
    EXPECT_EQ(plugin.getComponentTypes().find("spinner2d"), nullptr);
    EXPECT_EQ(resultOf([&] { componentTypes.remove(handle); }), HAYLEN_RESULT_STALE);
}

// A 3D component type of a plugin moves the nodes of a 3D tree through their registered type, as the built-in components of 3D do, and leaves with its owner.
TEST_F(ComponentTypesServiceTest, AddsA3DComponentTypeThatLiftsItsNodes) {
    Lifter lifter(types, addSpinType());
    const HaylenOwner owner = lifetimes.create({});
    static_cast<void>(componentTypes.add("lifter3d", {.type = lifter.type, .dimensions = kThreeD, .phases = kUpdate}, lifter.getClient(), owner));

    NodesPlugin& plugin = fixture.engine().getService<NodesPlugin>();
    const std::shared_ptr<World> world = plugin.createWorld();
    const std::shared_ptr<nodes3d::NodeTree3D> tree = world->getTree<nodes3d::NodeTree3D>();
    const std::shared_ptr<const ComponentType> type = plugin.getComponentTypes().find("lifter3d");
    ASSERT_NE(type, nullptr);

    nodes3d::Node3D crate = tree->add({});
    crate.setPosition({1.0F, 0.0F, -2.0F});
    static_cast<void>(crate.addComponent(type, {{"speed", 3.0}}));
    tree->getComponents().run(Phase::Update, 0.5F);
    EXPECT_EQ(crate.getPosition(), (math::Vec3{1.0F, 1.5F, -2.0F}));
    EXPECT_TRUE(tree->getComponents().isAnimating());

    // A 2D node does not take a type of 3D.
    const std::shared_ptr<nodes2d::NodeTree2D> tree2D = world->getTree<nodes2d::NodeTree2D>();
    EXPECT_THROW(static_cast<void>(tree2D->add({}).addComponent(type)), std::invalid_argument);

    lifetimes.end(owner);
    EXPECT_EQ(lifter.destroyed, 1);
    EXPECT_EQ(plugin.getComponentTypes().find("lifter3d"), nullptr);
}

TEST_F(ComponentTypesServiceTest, RefusesATypeWithoutDimensionsPhasesOrRegisteredValues) {
    Spinner spinner(types, addSpinType());
    constexpr std::array<std::uint32_t, 1> kFourD{4};
    constexpr std::array<std::uint32_t, 1> kNoPhase{7};

    EXPECT_EQ(resultOf([&] { static_cast<void>(componentTypes.add("spinner2d", {.type = spinner.type, .dimensions = kFourD, .phases = kUpdate}, spinner.getClient(), 0)); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { static_cast<void>(componentTypes.add("spinner2d", {.type = spinner.type, .dimensions = kTwoD, .phases = kNoPhase}, spinner.getClient(), 0)); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { static_cast<void>(componentTypes.add("spinner2d", {.type = spinner.type, .dimensions = kTwoD}, spinner.getClient(), 0)); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { static_cast<void>(componentTypes.add("spinner2d", {.type = 1'000'000U, .dimensions = kTwoD, .phases = kUpdate}, spinner.getClient(), 0)); }), HAYLEN_RESULT_NOT_FOUND);
    EXPECT_EQ(resultOf([&] { static_cast<void>(componentTypes.add("sprite2d", {.type = spinner.type, .dimensions = kTwoD, .phases = kUpdate}, spinner.getClient(), 0)); }), HAYLEN_RESULT_INVALID);
}

} // namespace haylen::nodes
