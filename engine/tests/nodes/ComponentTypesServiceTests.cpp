#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <format>
#include <functional>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "CatalogPlugin.h"
#include "LeverPlugin.h"
#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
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
#include "haylen/nodes/TreesClient.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"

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
            if (const std::function<void()> once = std::exchange(writing, {})) {
                once();
            }
        }
        [[nodiscard]] const core::Variant& invoke(HaylenInstance, std::uint32_t, std::span<const HaylenVariant>) override {
            return value;
        }
        [[nodiscard]] bool isValid(HaylenInstance) noexcept override {
            return true;
        }

        std::function<void()> writing;

      private:
        core::Variant value;
    };

    // A component type as a plugin of C writes one: it turns the node of each spinner at its speed, through the property `rotation` of the type `Node2D`, once for every tree.
    class Spinner final : public ComponentTypeProvider {
      public:
        Spinner(core::TypesClient typesClient, std::uint32_t spinType) noexcept : types(typesClient), type(spinType) {}

        [[nodiscard]] HaylenInstance create(const ComponentTypeClient::Component&) override {
            if (making) {
                making();
            }

            spins.emplace_back();
            return {.type = type, .pointer = &spins.back()};
        }
        void destroy(HaylenInstance) noexcept override {
            ++destroyed;
            if (const std::function<void()> once = std::exchange(destroying, {})) {
                once();
            }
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
        std::function<void()> making;
        std::function<void()> destroying;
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

    static void collectEvents(void* user, const void* item) {
        static_cast<std::vector<std::string>*>(user)->emplace_back(ComponentTypesClient::Event::fromC(*static_cast<const HaylenNodesComponentTypesEvent*>(item)).name);
    }

    test::EngineFixture fixture{{}, nullptr, {.appPlugins = {{.id = "c-levers", .entry = &haylen_plugin_c_levers}, {.id = "c-catalog", .entry = &haylen_plugin_c_catalog}}}};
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

// A plugin of C lists every component type, as an editor does: those of the engine with their group and dimensions, and one that another plugin adds and removes.
TEST_F(ComponentTypesServiceTest, APluginOfCListsTheTypesOfTheEngineAndOfPlugins) {
    const HaylenObject object = fixture.engine().findObject(core::Names::intern(TEST_CATALOG_SERVICE));
    const auto* catalog = static_cast<const TestCatalogTable*>(object.table);
    // clang-format off
    const auto find = [&](std::string_view name) {
        TestCatalogFinding finding{};
        EXPECT_EQ(catalog->findType(object.self, core::ContractValues::toC(name), &finding, nullptr), HAYLEN_RESULT_OK);
        return finding;
    };
    // clang-format on

    const ComponentTypes& registered = fixture.engine().getService<NodesPlugin>().getComponentTypes();
    const TestCatalogFinding sprite = find("sprite2d");
    EXPECT_EQ(sprite.matches, 1U);
    EXPECT_EQ(sprite.entries, registered.getTypes().size());
    EXPECT_EQ(sprite.type, registered.find("sprite2d")->getValues().getId());
    EXPECT_EQ(sprite.dimensions, 1U);
    EXPECT_EQ(sprite.lastDimension, 2U);
    EXPECT_TRUE(sprite.drawable);
    EXPECT_EQ(find("lever").matches, 1U);
    EXPECT_FALSE(find("lever").drawable);
    EXPECT_EQ(find("spinner3d").matches, 0U);

    Spinner spinner(types, addSpinType());
    const HaylenOwner owner = lifetimes.create({});
    componentTypes.add("spinner3d", {.type = spinner.type, .dimensions = kThreeD, .phases = kUpdate}, spinner.getClient(), owner);
    EXPECT_EQ(find("spinner3d").type, spinner.type);
    EXPECT_EQ(find("spinner3d").lastDimension, 3U);
    lifetimes.end(owner);
    EXPECT_EQ(find("spinner3d").matches, 0U);
}

// A component of a plugin gives another node a component of a type that the tree held none of yet, such as the particles of its sparks, while it is made itself.
TEST_F(ComponentTypesServiceTest, AComponentAddsOneOfAnotherTypeAsItIsMade) {
    Spinner spinner(types, addSpinType());
    componentTypes.add("spinner2d", {.type = spinner.type, .dimensions = kTwoD, .phases = kUpdate}, spinner.getClient(), lifetimes.create({}));

    NodesPlugin& plugin = fixture.engine().getService<NodesPlugin>();
    const std::shared_ptr<World> world = plugin.createWorld();
    const std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    const std::shared_ptr<const ComponentType> sparks = plugin.getComponentTypes().find("particles2d");
    nodes2d::Node2D helper = tree->add({});
    spinner.making = [&] { static_cast<void>(helper.addComponent(sparks)); };

    const Component component = tree->add({}).addComponent(plugin.getComponentTypes().find("spinner2d"), {{"speed", 2.0}});
    EXPECT_DOUBLE_EQ(component.get("speed").getNumber(), 2.0);
    EXPECT_TRUE(tree->getComponents().has(helper, *sparks));
}

// A component of a plugin that goes cleans up around its node as its values are destroyed: it takes the parent of the node along, moves its own type to another node and leaves a tree that still holds every other component in its place.
TEST_F(ComponentTypesServiceTest, AComponentChangesTheTreeAsItIsDestroyed) {
    Spinner spinner(types, addSpinType());
    componentTypes.add("spinner2d", {.type = spinner.type, .dimensions = kTwoD, .phases = kUpdate}, spinner.getClient(), lifetimes.create({}));

    NodesPlugin& plugin = fixture.engine().getService<NodesPlugin>();
    const std::shared_ptr<World> world = plugin.createWorld();
    const std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    const std::shared_ptr<const ComponentType> type = plugin.getComponentTypes().find("spinner2d");
    nodes2d::Node2D cart = tree->add({});
    nodes2d::Node2D wheel = tree->add(cart, {});
    nodes2d::Node2D gear = tree->add({});
    nodes2d::Node2D mill = tree->add({});
    nodes2d::Node2D crank = tree->add({});
    static_cast<void>(wheel.addComponent(type, {{"speed", 2.0}}));
    Component geared = gear.addComponent(type, {{"speed", 3.0}});
    const Component turning = mill.addComponent(type, {{"speed", 4.0}});

    // clang-format off
    spinner.destroying = [&] {
        cart.destroy();
        geared.remove();
        static_cast<void>(crank.addComponent(type, {{"speed", 5.0}}));
    };
    // clang-format on
    wheel.destroy();
    EXPECT_EQ(spinner.destroyed, 2);
    EXPECT_FALSE(cart.isValid());
    EXPECT_FALSE(tree->getComponents().has(gear, *type));
    EXPECT_DOUBLE_EQ(turning.get("speed").getNumber(), 4.0);
    EXPECT_DOUBLE_EQ(tree->getComponents().get(crank, *type, "speed").getNumber(), 5.0);
    EXPECT_EQ(tree->size(), 3U);

    tree->getComponents().run(Phase::Update, 1.0F);
    EXPECT_FLOAT_EQ(mill.getRotation(), 4.0F);
}

// The setter of a plugin adds and removes components of its own type while a new one or a copy takes its options, and every node keeps the values of its own component.
TEST_F(ComponentTypesServiceTest, ASetterAddsAComponentOfItsTypeWhileANewOneTakesItsOptions) {
    Spinner spinner(types, addSpinType());
    componentTypes.add("spinner2d", {.type = spinner.type, .dimensions = kTwoD, .phases = kUpdate}, spinner.getClient(), lifetimes.create({}));

    NodesPlugin& plugin = fixture.engine().getService<NodesPlugin>();
    const std::shared_ptr<World> world = plugin.createWorld();
    const std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    const std::shared_ptr<const ComponentType> type = plugin.getComponentTypes().find("spinner2d");
    nodes2d::Node2D gear = tree->add({});
    nodes2d::Node2D mill = tree->add({});
    nodes2d::Node2D crank = tree->add({});
    nodes2d::Node2D wheel = tree->add({});
    nodes2d::Node2D pump = tree->add({});
    Component geared = gear.addComponent(type, {{"speed", 3.0}});

    accessors.writing = [&] { static_cast<void>(crank.addComponent(type, {{"speed", 5.0}})); };
    const Component turning = mill.addComponent(type, {{"speed", 4.0}});
    EXPECT_DOUBLE_EQ(turning.get("speed").getNumber(), 4.0);
    EXPECT_DOUBLE_EQ(tree->getComponents().get(crank, *type, "speed").getNumber(), 5.0);

    accessors.writing = [&] { geared.remove(); };
    const Component pumping = pump.addComponent(type, {{"speed", 2.0}});
    EXPECT_FALSE(tree->getComponents().has(gear, *type));
    EXPECT_DOUBLE_EQ(pumping.get("speed").getNumber(), 2.0);
    EXPECT_DOUBLE_EQ(turning.get("speed").getNumber(), 4.0);
    EXPECT_DOUBLE_EQ(tree->getComponents().get(crank, *type, "speed").getNumber(), 5.0);

    accessors.writing = [&] { static_cast<void>(wheel.addComponent(type, {{"speed", 6.0}})); };
    const nodes2d::Node2D twin = mill.clone();
    EXPECT_DOUBLE_EQ(tree->getComponents().get(twin, *type, "speed").getNumber(), 4.0);
    EXPECT_DOUBLE_EQ(tree->getComponents().get(wheel, *type, "speed").getNumber(), 6.0);

    // A setter that takes its own component off leaves the node without one.
    accessors.writing = [&] { tree->getComponents().remove(gear, *type); };
    EXPECT_THROW(static_cast<void>(gear.addComponent(type, {{"speed", 7.0}})), std::invalid_argument);
    EXPECT_FALSE(tree->getComponents().has(gear, *type));
    EXPECT_EQ(tree->getComponents().size(), 5U);
}

// A plugin that takes away its type or a node, or fills the node, while it makes a component leaves a tree that holds only whole components, and every value it made ends.
TEST_F(ComponentTypesServiceTest, AMakerTakesItsTypeOrItsNodeAwayWhileItMakesAComponent) {
    Spinner spinner(types, addSpinType());
    const HaylenOwner owner = lifetimes.create({});
    componentTypes.add("spinner2d", {.type = spinner.type, .dimensions = kTwoD, .phases = kUpdate}, spinner.getClient(), owner);

    NodesPlugin& plugin = fixture.engine().getService<NodesPlugin>();
    const std::shared_ptr<World> world = plugin.createWorld();
    const std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    const std::shared_ptr<const ComponentType> type = plugin.getComponentTypes().find("spinner2d");
    nodes2d::Node2D gear = tree->add({});
    nodes2d::Node2D mill = tree->add({});
    ComponentStore& components = tree->getComponents();

    // clang-format off
    const auto makeOnce = [&spinner](std::function<void()> step) {
        spinner.making = [&spinner, step = std::move(step)] {
            const std::function<void()> once = step;
            spinner.making = nullptr;
            once();
        };
    };
    // clang-format on
    makeOnce([&] { static_cast<void>(mill.addComponent(type, {{"speed", 2.0}})); });
    EXPECT_THROW(static_cast<void>(mill.addComponent(type, {{"speed", 3.0}})), std::invalid_argument);
    EXPECT_EQ(components.count(*type), 1U);
    EXPECT_DOUBLE_EQ(components.get(mill, *type, "speed").getNumber(), 2.0);

    makeOnce([&] { gear.destroy(); });
    EXPECT_THROW(static_cast<void>(gear.addComponent(type)), std::invalid_argument);
    EXPECT_EQ(components.count(*type), 1U);

    // A clone of a component whose type goes meanwhile holds none.
    makeOnce([&] { lifetimes.end(owner); });
    const nodes2d::Node2D twin = mill.clone();
    EXPECT_TRUE(twin.isValid());
    EXPECT_EQ(components.size(), 0U);
    EXPECT_EQ(spinner.destroyed, static_cast<int>(spinner.spins.size()));
}

// A 3D component type of a plugin moves the nodes of a 3D tree through their registered type, as the built-in components of 3D do, and leaves with its owner.
TEST_F(ComponentTypesServiceTest, AddsA3DComponentTypeThatLiftsItsNodes) {
    Lifter lifter(types, addSpinType());
    const HaylenOwner owner = lifetimes.create({});
    componentTypes.add("lifter3d", {.type = lifter.type, .dimensions = kThreeD, .phases = kUpdate}, lifter.getClient(), owner);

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

// The events that a type of a plugin of C tells reach the listeners of the contract and of C++ alike, each until its owner ends, and a name that the type lacks is refused with those that it has.
TEST_F(ComponentTypesServiceTest, TellsTheEventsOfAComponentTypeOfAPlugin) {
    NodesPlugin& plugin = fixture.engine().getService<NodesPlugin>();
    const std::shared_ptr<World> world = plugin.createWorld();
    const std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    const nodes2d::Node2D gate = tree->add({.name = "Gate"});
    Component lever = gate.addComponent(plugin.getComponentTypes().find("lever"));

    std::vector<std::string> events;
    componentTypes.getEvents("lever", {.write = &collectEvents, .user = &events});
    EXPECT_EQ(events, std::vector<std::string>{"pulled"});

    const TreesClient trees = fixture.engine().getClient<TreesClient>();
    const HaylenOwner owner = lifetimes.create({});
    std::vector<std::string> heard;
    int first = 0;
    // clang-format off
    trees.listenComponent(tree->getKey(), gate.getKey(), "lever", "pulled", core::ContractCallback::make<TreesClient::Told>([&heard](const TreesClient::Told& told) {
        heard.push_back(std::format("{} {} {:.1f} {}", told.type, told.event, told.value.find("force")->getNumber(), told.value.find("pulls")->getInteger()));
    }), owner);
    // clang-format on
    static_cast<void>(lever.on("pulled", [&first](const core::Variant&) { ++first; }, {.once = true}));

    // clang-format off
    const auto pull = [this, &lever](double force) {
        lever.set("force", core::Variant::fromNumber(0.0));
        fixture.frames(1);
        lever.set("force", core::Variant::fromNumber(force));
        fixture.frames(2);
    };
    // clang-format on
    pull(0.5);
    EXPECT_TRUE(heard.empty());
    pull(1.5);
    pull(2.0);
    EXPECT_EQ(heard, (std::vector<std::string>{"lever pulled 1.5 1", "lever pulled 2.0 2"}));
    EXPECT_EQ(first, 1);

    lifetimes.end(owner);
    pull(3.0);
    EXPECT_EQ(heard.size(), 2U);

    EXPECT_THROW(static_cast<void>(lever.on("pushed", [](const core::Variant&) {})), std::invalid_argument);
    EXPECT_EQ(resultOf([&] { componentTypes.emit(tree->getKey(), gate.getKey(), "lever", "pushed", {}); }), HAYLEN_RESULT_INVALID);
    static_cast<void>(gate.addComponent(plugin.getComponentTypes().find("animator2d")));
    EXPECT_EQ(resultOf([&] { componentTypes.emit(tree->getKey(), gate.getKey(), "animator2d", "complete", {}); }), HAYLEN_RESULT_INVALID);
}

// A phase tells its events once every component ran, so a listener destroys nodes, and one that it destroyed tells nothing.
TEST_F(ComponentTypesServiceTest, AListenerDestroysTheNodeOfALaterEvent) {
    NodesPlugin& plugin = fixture.engine().getService<NodesPlugin>();
    const std::shared_ptr<World> world = plugin.createWorld();
    const std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    const std::shared_ptr<const ComponentType> type = plugin.getComponentTypes().find("lever");
    nodes2d::Node2D bridge = tree->add({});
    nodes2d::Node2D gate = tree->add({});
    int fallen = 0;
    int opened = 0;
    // clang-format off
    static_cast<void>(bridge.addComponent(type, {{"force", 1.0}}).on("pulled", [&gate, &fallen](const core::Variant&) {
        ++fallen;
        gate.destroy();
    }));
    // clang-format on
    static_cast<void>(gate.addComponent(type, {{"force", 1.0}}).on("pulled", [&opened](const core::Variant&) { ++opened; }));

    fixture.frames(2);
    EXPECT_EQ(fallen, 1);
    EXPECT_EQ(opened, 0);
    EXPECT_FALSE(gate.isValid());
}

TEST_F(ComponentTypesServiceTest, RefusesATypeWithoutDimensionsPhasesOrRegisteredValues) {
    Spinner spinner(types, addSpinType());
    constexpr std::array<std::uint32_t, 1> kFourD{4};
    constexpr std::array<std::uint32_t, 1> kNoPhase{7};

    EXPECT_EQ(resultOf([&] { componentTypes.add("spinner2d", {.type = spinner.type, .dimensions = kFourD, .phases = kUpdate}, spinner.getClient(), test::Owners::make(fixture.engine())); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { componentTypes.add("spinner2d", {.type = spinner.type, .dimensions = kTwoD, .phases = kNoPhase}, spinner.getClient(), test::Owners::make(fixture.engine())); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { componentTypes.add("spinner2d", {.type = spinner.type, .dimensions = kTwoD}, spinner.getClient(), test::Owners::make(fixture.engine())); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { componentTypes.add("spinner2d", {.type = 1'000'000U, .dimensions = kTwoD, .phases = kUpdate}, spinner.getClient(), test::Owners::make(fixture.engine())); }), HAYLEN_RESULT_NOT_FOUND);
    EXPECT_EQ(resultOf([&] { componentTypes.add("haylen.spinner2d", {.type = spinner.type, .dimensions = kTwoD, .phases = kUpdate}, spinner.getClient(), test::Owners::make(fixture.engine())); }), HAYLEN_RESULT_INVALID);
}

} // namespace haylen::nodes
