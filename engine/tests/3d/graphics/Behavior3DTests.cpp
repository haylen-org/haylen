#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/animation/Animation3DPlugin.hpp"
#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/graphics/Behavior3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/nodes/BehaviorCall3D.hpp"
#include "haylen/3d/nodes/BehaviorOperation3D.hpp"
#include "haylen/3d/nodes/BehaviorOperations3D.hpp"
#include "haylen/3d/nodes/BehaviorReference3D.hpp"
#include "haylen/3d/nodes/BehaviorSetup3D.hpp"
#include "haylen/3d/nodes/BehaviorValue3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/AllocationTracker.hpp"
#include "support/BehaviorModel.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/GltfFiles.hpp"

namespace haylen::graphics3d {

// Runs the behavior graphs of the house of `test::BehaviorModel` in copies that the frames update.
class Behavior3DTest : public ::testing::Test {
  protected:
    using Value = nodes3d::BehaviorValue3D;

    // An event that a graph sent, with copies of its values.
    struct Heard {
        std::string id;
        std::vector<Value> values;
    };

    // Doubles its amount as the graph activates it, and keeps the copy that ran it.
    class Doubling final : public nodes3d::BehaviorOperation3D {
      public:
        Doubling(const Graphics3DPlugin& owner, std::optional<nodes3d::Node3D>& reached) : plugin(owner), root(reached) {}

        void activate(nodes3d::BehaviorCall3D& call, std::size_t, std::uint32_t) const override {
            const std::optional<Behavior3D> behavior = plugin.findBehavior(call.getPlayer());
            root = behavior ? std::optional(nodes3d::Node3D::from(behavior->getComponent().getNode())) : std::nullopt;
            call.setOutput(0, Value::fromFloat(call.getInput(0).getFloat() * 2.0));
            call.follow(0);
        }

      private:
        const Graphics3DPlugin& plugin;
        std::optional<nodes3d::Node3D>& root;
    };

    [[nodiscard]] Graphics3DPlugin& graphics() {
        return app.engine().getService<Graphics3DPlugin>();
    }

    [[nodiscard]] nodes3d::Node3D place(const std::string& path, math::Vec3 position = {}) {
        const Model3D model = app.engine().getAssets().load<Model3D>("model3d", path);
        nodes3d::NodeProperties3D properties;
        properties.position = position;
        return graphics().instantiate(model, *tree, {}, properties);
    }

    [[nodiscard]] Behavior3D behaviorOf(const nodes3d::Node3D& root) {
        return Behavior3D(root.findComponent(graphics().getBehaviorType()));
    }

    // Keeps every event of the graph until the test ends.
    void listen(const Behavior3D& behavior) {
        // clang-format off
        static_cast<void>(behavior.onEvent([this](const Behavior3D::Event& event) {
            heard.push_back({.id = std::string(event.id), .values = {event.values.begin(), event.values.end()}});
        }, {.owner = lifetime.getLifetime()}));
        // clang-format on
    }

    // A ray that looks down on the door of a house at the origin through its glass.
    [[nodiscard]] static math::Ray3D getRay() {
        return {.origin = {1.25F, 0.25F, 5.0F}, .direction = {0.0F, 0.0F, -1.0F}};
    }

    // A test file with a graph that does nothing, so the app reaches its objects by their pointers.
    [[nodiscard]] static test::GltfFiles::File withStillGraph(const std::string& path) {
        test::GltfFiles::File file = test::GltfFiles::unpack(io::Package::openDirectory(test::GltfFiles::getFolder())->read("content/" + path));
        file.document["extensionsUsed"].push_back("KHR_interactivity");
        file.document["extensions"]["KHR_interactivity"]["graphs"] = core::Json::array({core::Json{{"name", "still"}}});
        return file;
    }

    // The quad of morph targets with a graph that does nothing and the graph `play`, which plays the clip of its weights over and over.
    [[nodiscard]] static test::GltfFiles::File withPlayedWeights() {
        test::GltfFiles::File file = withStillGraph("morph.glb");
        // clang-format off
        file.document["extensions"]["KHR_interactivity"]["graphs"].push_back(core::Json::parse(R"({
            "name": "play",
            "types": [{"signature": "float"}, {"signature": "ref"}],
            "declarations": [{"op": "event/onStart"}, {"op": "animation/start"}],
            "nodes": [
                {"declaration": 0, "flows": {"out": {"node": 1}}},
                {"declaration": 1, "values": {"animation": {"type": 1, "value": ["/animations/0"]}, "startTime": {"type": 0, "value": [0]}, "endTime": {"type": 0, "value": [100000]}, "speed": {"type": 0, "value": [1]}}}
            ]
        })"));
        // clang-format on
        return file;
    }

    // What some frames of the app allocate once those before them grew every pool.
    [[nodiscard]] std::size_t measureFrames() {
        app.frames(60);
        const test::AllocationTracker tracker;
        app.frames(20);
        return tracker.getAllocations();
    }

    [[nodiscard]] static std::map<std::string, std::string> getFiles() {
        return test::BehaviorModel::getPackageFiles({{"house.glb", test::BehaviorModel::file()}, {"custom.glb", test::BehaviorModel::customFile()}, {"character.glb", withStillGraph("character.glb")}, {"morph.glb", withPlayedWeights()}});
    }

    std::vector<Heard> heard;
    core::LifetimeSource lifetime;
    test::EngineFixture app{getFiles()};
    std::shared_ptr<nodes::World> world = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<nodes3d::NodeTree3D> tree = world->getTree<nodes3d::NodeTree3D>();
    std::shared_ptr<RenderWorld3D> renderWorld = graphics().getRenderWorld(*world);
};

TEST_F(Behavior3DTest, AnswersTheEventsOfTheAppInOneCopyAlone) {
    const nodes3d::Node3D first = place("house.glb");
    const nodes3d::Node3D second = place("house.glb", {10.0F, 0.0F, 0.0F});
    const Behavior3D behavior = behaviorOf(first);
    listen(behavior);
    EXPECT_EQ(behavior.getGraph(), "house");
    ASSERT_EQ(behavior.getEvents().size(), 4U);
    EXPECT_EQ(behavior.getEvents()[0].id, "door:open");
    EXPECT_EQ(behavior.getVariable("open"), Value::fromBool(false));

    const std::vector<Behavior3D::Argument> arguments{{.id = "height", .value = Value::fromFloat(3.0)}};
    behavior.emit("door:open", arguments);
    app.frames(1);
    EXPECT_EQ(first.find("House/Door").getPosition(), math::Vec3(1.0F, 3.0F, 0.0F));
    EXPECT_EQ(second.find("House/Door").getPosition(), math::Vec3(1.0F, 0.0F, 0.0F));
    EXPECT_EQ(behavior.getVariable("open"), Value::fromBool(true));
    EXPECT_EQ(behaviorOf(second).getVariable("open"), Value::fromBool(false));
    ASSERT_EQ(heard.size(), 1U);
    EXPECT_EQ(heard[0].id, "door:opened");
    EXPECT_EQ(heard[0].values, (std::vector<Value>{Value::fromReference({.kind = nodes3d::BehaviorReference3D::Kind::Node, .id = 1}), Value::fromFloat(3.0)}));

    behavior.emit("door:open");
    app.frames(1);
    EXPECT_EQ(first.find("House/Door").getPosition().y, 2.0F) << "A value that the app leaves out is the one of the file.";
}

TEST_F(Behavior3DTest, RefusesWhatItsGraphLacks) {
    const Behavior3D behavior = behaviorOf(place("house.glb"));
    const std::vector<Behavior3D::Argument> unknown{{.id = "width", .value = Value::fromFloat(3.0)}};
    const std::vector<Behavior3D::Argument> wrong{{.id = "height", .value = Value::fromBool(true)}};
    EXPECT_THROW(behavior.emit("door:close"), std::invalid_argument);
    EXPECT_THROW(behavior.emit("door:open", unknown), std::invalid_argument);
    EXPECT_THROW(behavior.emit("door:open", wrong), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(behavior.getVariable("closed")), std::invalid_argument);
    EXPECT_THROW(behavior.setVariable("speed", Value::fromInt(1)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(behavior.getProperty("/nodes/9/translation")), std::invalid_argument);
    EXPECT_THROW(behavior.setProperty("/nodes/1/translation", Value::fromFloat(1.0)), std::invalid_argument);
    EXPECT_THROW(behavior.setProperty("/nodes.length", Value::fromInt(1)), std::invalid_argument);
    EXPECT_THROW(behavior.setGraph("garden"), std::invalid_argument);
    EXPECT_THROW(Behavior3D(tree->add({}).addComponent(graphics().getMeshType())), std::invalid_argument);
}

// The materials of a file belong to every copy of its model, so a copy whose graph moves one takes a material of its own.
TEST_F(Behavior3DTest, ReadsAndSetsTheObjectsOfItsCopy) {
    const Behavior3D first = behaviorOf(place("house.glb"));
    const Behavior3D second = behaviorOf(place("house.glb"));
    constexpr std::string_view kRoughness = "/materials/0/pbrMetallicRoughness/roughnessFactor";
    EXPECT_EQ(first.getProperty(kRoughness), Value::fromFloat(0.5));
    first.setProperty(kRoughness, Value::fromFloat(0.25));
    EXPECT_EQ(first.getProperty(kRoughness), Value::fromFloat(0.25));
    EXPECT_EQ(second.getProperty(kRoughness), Value::fromFloat(0.5));

    first.setProperty("/extensions/KHR_lights_punctual/lights/0/intensity", Value::fromFloat(4.0));
    EXPECT_EQ(first.getProperty("/extensions/KHR_lights_punctual/lights/0/intensity"), Value::fromFloat(4.0));
    EXPECT_EQ(first.getProperty("/nodes.length"), Value::fromInt(5));
    EXPECT_EQ(first.getProperty("/nodes/1/parent"), Value::fromReference({.kind = nodes3d::BehaviorReference3D::Kind::Node, .id = 0}));
    EXPECT_EQ(first.getProperty("/materials/0/pbrMetallicRoughness/baseColorFactor"), Value::fromVec4({1.0F, 0.0F, 0.0F, 1.0F}));

    first.setProperty(kRoughness, Value::fromFloat(std::numeric_limits<double>::quiet_NaN()));
    EXPECT_EQ(first.getProperty(kRoughness), Value::fromFloat(0.25)) << "A value that the property never takes leaves it as it is.";
}

// The ray passes the glass, which takes no pointer, and the node that it presses is the one of the copy that it reaches.
TEST_F(Behavior3DTest, HearsThePointerThatPressesItsNodes) {
    nodes3d::Node3D root = place("house.glb");
    listen(behaviorOf(root));
    app.frames(1);
    const std::optional<Graphics3DPlugin::PickedNode> pressed = graphics().selectNode(*renderWorld, getRay(), 2);
    ASSERT_TRUE(pressed.has_value());
    EXPECT_EQ(pressed->root, root);
    EXPECT_EQ(pressed->node.getName(), "Door");
    EXPECT_NEAR(pressed->distance, 5.0F, 1e-4F);
    app.frames(1);
    ASSERT_EQ(heard.size(), 1U);
    EXPECT_EQ(heard[0].id, "door:pressed");
    ASSERT_EQ(heard[0].values.size(), 3U);
    EXPECT_EQ(heard[0].values[0], Value::fromInt(2));
    EXPECT_EQ(heard[0].values[1], Value::fromReference({.kind = nodes3d::BehaviorReference3D::Kind::Node, .id = 1}));
    EXPECT_NEAR(math::Vec3::distance(heard[0].values[2].getVec3(), {1.25F, 0.25F, 0.0F}), 0.0F, 1e-4F);

    math::Ray3D beside = getRay();
    beside.origin.x = -3.0F;
    EXPECT_FALSE(graphics().selectNode(*renderWorld, beside).has_value());
    root.setVisible(false);
    app.frames(1);
    EXPECT_FALSE(graphics().selectNode(*renderWorld, getRay()).has_value()) << "A hidden copy takes no press.";
}

// A wall in front of a node takes the press while the views show it, and lets the press pass once it only casts its shadow.
TEST_F(Behavior3DTest, StopsThePointerAtWhatTheViewsShow) {
    static_cast<void>(place("house.glb"));
    MeshData3D data;
    data.positions = {{-5.0F, -5.0F, 0.0F}, {5.0F, -5.0F, 0.0F}, {5.0F, 5.0F, 0.0F}, {-5.0F, 5.0F, 0.0F}};
    data.indices = {0, 1, 2, 0, 2, 3};
    const math::Mat4 between = math::Mat4::compose({0.0F, 0.0F, 4.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F});
    const MeshInstance3D wall = renderWorld->add({.mesh = Mesh3D::create(app.engine().getGraphics(), data, {.pickable = true}), .materials = {Material3D::create()}, .transform = between});
    app.frames(1);
    EXPECT_FALSE(graphics().selectNode(*renderWorld, getRay()).has_value());
    renderWorld->setShadowOnly(wall, true);
    EXPECT_TRUE(graphics().selectNode(*renderWorld, getRay()).has_value());
}

// A pointer that moves to another copy leaves the first one, and one that rests tells the graph nothing twice.
TEST_F(Behavior3DTest, HearsThePointerThatEntersAndLeavesItsNodes) {
    listen(behaviorOf(place("house.glb")));
    const Behavior3D second = behaviorOf(place("house.glb", {10.0F, 0.0F, 0.0F}));
    app.frames(1);
    ASSERT_TRUE(graphics().hoverNode(*renderWorld, getRay()).has_value());
    app.frames(1);
    ASSERT_TRUE(graphics().hoverNode(*renderWorld, getRay()).has_value());
    app.frames(1);
    ASSERT_EQ(heard.size(), 1U);
    EXPECT_EQ(heard[0].id, "door:hover");
    EXPECT_EQ(heard[0].values, std::vector<Value>{Value::fromBool(true)});

    listen(second);
    math::Ray3D other = getRay();
    other.origin.x += 10.0F;
    ASSERT_TRUE(graphics().hoverNode(*renderWorld, other).has_value());
    app.frames(1);
    ASSERT_EQ(heard.size(), 3U);
    EXPECT_EQ(heard[1].values, std::vector<Value>{Value::fromBool(false)});
    EXPECT_EQ(heard[2].values, std::vector<Value>{Value::fromBool(true)});

    EXPECT_FALSE(graphics().hoverNode(*renderWorld, std::nullopt).has_value());
    app.frames(1);
    ASSERT_EQ(heard.size(), 4U);
    EXPECT_EQ(heard[3].values, std::vector<Value>{Value::fromBool(false)});
}

// The first update starts the animation at its first key, and the half of its time shows its middle.
TEST_F(Behavior3DTest, RunsTheGraphThatTheAppPicks) {
    const nodes3d::Node3D root = place("house.glb");
    const Behavior3D behavior = behaviorOf(root);
    behavior.setGraph("raise");
    EXPECT_EQ(behavior.getGraph(), "raise");
    app.frames(9, 0.125);
    EXPECT_NEAR(root.find("House/Door").getPosition().y, 2.0F, 1e-4F);
    EXPECT_NEAR(behavior.getTime(), 1.0, 1e-6);

    behavior.setPaused(true);
    app.frames(2, 0.125);
    EXPECT_NEAR(root.find("House/Door").getPosition().y, 2.0F, 1e-4F);
    behavior.setPaused(false);
    app.frames(9, 0.125);
    EXPECT_NEAR(root.find("House/Door").getPosition().y, 4.0F, 1e-4F);

    behavior.restart();
    app.frames(5, 0.125);
    EXPECT_NEAR(root.find("House/Door").getPosition().y, 1.0F, 1e-4F);
}

TEST_F(Behavior3DTest, TellsWhyAGraphDoesNotRun) {
    const Behavior3D behavior = behaviorOf(place("house.glb"));
    EXPECT_EQ(behavior.getProblem(), "");
    behavior.setGraph("broken");
    app.frames(1);
    EXPECT_NE(behavior.getProblem().find("The behavior graph \"broken\" of \"house.glb\" does not run."), std::string::npos) << behavior.getProblem();
    EXPECT_THROW(behavior.emit("door:open"), std::logic_error);
    EXPECT_TRUE(behavior.getEvents().empty());

    const nodes3d::Node3D stray = tree->add({});
    const Behavior3D lonely(stray.addComponent(graphics().getBehaviorType()));
    EXPECT_NE(lonely.getProblem().find("is no root of a copy of a model with behavior graphs."), std::string::npos) << lonely.getProblem();
    ASSERT_EQ(app.engine().getError(), nullptr) << app.engine().getError()->what();
}

// The first nodes of two trees have the same keys, such as those of a scene and of a view beside it, and a copy in each keeps its own materials.
TEST_F(Behavior3DTest, KeepsTheMaterialsOfTheCopiesOfTwoTreesApart) {
    constexpr std::string_view kRoughness = "/materials/0/pbrMetallicRoughness/roughnessFactor";
    const std::shared_ptr<nodes::World> beside = app.engine().getService<nodes::NodesPlugin>().createWorld();
    const nodes3d::Node3D first = place("house.glb");
    const nodes3d::Node3D second = graphics().instantiate(app.engine().getAssets().load<Model3D>("model3d", "house.glb"), *beside->getTree<nodes3d::NodeTree3D>(), {}, {});
    ASSERT_EQ(first.getKey(), second.getKey());

    behaviorOf(first).setProperty(kRoughness, Value::fromFloat(0.1));
    EXPECT_EQ(behaviorOf(first).getProperty(kRoughness), Value::fromFloat(0.1F));
    EXPECT_EQ(behaviorOf(second).getProperty(kRoughness), Value::fromFloat(0.5));
}

// A clone of a copy is a copy of the model too, with variables and materials of its own.
TEST_F(Behavior3DTest, RunsInAClone) {
    const nodes3d::Node3D root = place("house.glb");
    const nodes3d::Node3D copy = root.clone();
    const Behavior3D behavior = behaviorOf(copy);
    listen(behavior);
    behavior.setProperty("/materials/0/pbrMetallicRoughness/roughnessFactor", Value::fromFloat(0.1));
    behavior.emit("door:open");
    app.frames(1);
    EXPECT_EQ(copy.find("House/Door").getPosition().y, 2.0F);
    EXPECT_EQ(root.find("House/Door").getPosition().y, 0.0F);
    EXPECT_EQ(behaviorOf(root).getProperty("/materials/0/pbrMetallicRoughness/roughnessFactor"), Value::fromFloat(0.5));
    EXPECT_EQ(heard.size(), 1U);
}

// A bone takes the parts that the graph sets, and the clip of its animator keeps the others.
TEST_F(Behavior3DTest, MovesTheBonesOfACharacter) {
    const nodes3d::Node3D root = place("character.glb");
    const Behavior3D behavior = behaviorOf(root);
    app.frames(1);
    constexpr std::string_view kSpine = "/nodes/3/translation";
    EXPECT_EQ(behavior.getProperty(kSpine), Value::fromVec3({0.0F, 1.0F, 0.0F}));
    behavior.setProperty(kSpine, Value::fromVec3({0.0F, 3.0F, 0.0F}));
    EXPECT_EQ(behavior.getProperty(kSpine), Value::fromVec3({0.0F, 3.0F, 0.0F}));
    app.frames(2);

    const animation3d::Animator3D animator(root.findComponent(app.engine().getService<animation3d::Animation3DPlugin>().getAnimatorType()));
    ASSERT_NE(animator.getPose(), nullptr);
    const std::optional<std::size_t> spine = animator.getPose()->getSkeleton().findBone("Spine");
    ASSERT_TRUE(spine.has_value());
    EXPECT_EQ(animator.getPose()->getLocalTransforms()[*spine].position, math::Vec3(0.0F, 3.0F, 0.0F));
    const Value head = behavior.getProperty("/nodes/5/globalMatrix");
    EXPECT_GT(head.numbers[13], 3.0) << "The head rides on the spine.";
}

// The clip of the weights that a graph plays allocates nothing in the frames that go on with it.
TEST_F(Behavior3DTest, SetsTheWeightsOfTheMorphTargets) {
    const std::size_t empty = measureFrames();
    const nodes3d::Node3D root = place("morph.glb");
    const Behavior3D behavior = behaviorOf(root);
    EXPECT_EQ(behavior.getProperty("/nodes/0/weights.length"), Value::fromInt(2));
    EXPECT_EQ(behavior.getProperty("/nodes/0/weights/1"), Value::fromFloat(0.75));
    behavior.setProperty("/nodes/0/weights/1", Value::fromFloat(0.5));
    const std::span<const float> weights = graphics().getMorphWeights(root.find("Quad").findComponent(graphics().getMeshType()));
    EXPECT_EQ(std::vector<float>(weights.begin(), weights.end()), (std::vector<float>{0.25F, 0.5F}));
    EXPECT_THROW(static_cast<void>(behavior.getProperty("/nodes/0/weights/2")), std::invalid_argument);

    behavior.setGraph("play");
    EXPECT_EQ(measureFrames(), empty);
    EXPECT_NE(behavior.getProperty("/nodes/0/weights/1"), Value::fromFloat(0.5));
}

// A graph sees the camera of the last frame in the space of the root of its copy, and none before a view shows its world.
TEST_F(Behavior3DTest, ReadsTheCameraThatShowsItsCopy) {
    ASSERT_TRUE(app.readShaders3D());
    nodes3d::Node3D root = place("house.glb", {2.0F, 0.0F, 0.0F});
    const Behavior3D behavior = behaviorOf(root);
    constexpr std::string_view kPosition = "/extensions/KHR_interactivity/activeCamera/position";
    EXPECT_TRUE(std::isnan(behavior.getProperty(kPosition).numbers[0]));

    Camera3D camera;
    camera.position = {3.0F, 1.0F, 8.0F};
    camera.farPlane = 40.0F;
    // clang-format off
    app.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this, &camera](core::Engine& engine) {
        engine.getService<Renderer3D>().render(renderWorld, camera);
    }));
    // clang-format on
    app.frames(2);
    EXPECT_EQ(behavior.getProperty(kPosition), Value::fromVec3({1.0F, 1.0F, 8.0F}));
    EXPECT_NEAR(behavior.getProperty("/extensions/KHR_interactivity/activeCamera/perspective/yfov").getFloat(), camera.fieldOfView, 1e-4);
    EXPECT_NEAR(behavior.getProperty("/extensions/KHR_interactivity/activeCamera/perspective/zfar").getFloat(), 40.0, 1e-4);
    EXPECT_TRUE(std::isnan(behavior.getProperty("/extensions/KHR_interactivity/activeCamera/orthographic/xmag").getFloat()));

    // The camera looks the same way through the copy that a negative scale mirrors.
    for (const math::Vec3 mirror : {math::Vec3{-1.0F, 1.0F, 1.0F}, math::Vec3{1.0F, -1.0F, 1.0F}, math::Vec3{1.0F, 1.0F, -1.0F}}) {
        root.setScale(mirror);
        camera.rotation = math::Quat::fromAxisAngle(math::Vec3::up(), 0.4F);
        app.frames(1);
        const Value turn = behavior.getProperty("/extensions/KHR_interactivity/activeCamera/rotation");
        const nodes3d::Node3D shown = root.add({.rotation = {static_cast<float>(turn.numbers[0]), static_cast<float>(turn.numbers[1]), static_cast<float>(turn.numbers[2]), static_cast<float>(turn.numbers[3])}});
        EXPECT_TRUE(math::Vec3::approximately(shown.getWorldMatrix().applyVector(math::Vec3::forward()), camera.rotation.rotate(math::Vec3::forward()), 1e-4F)) << mirror.x << " " << mirror.y << " " << mirror.z;
    }
}

// A copy keeps its handle as its file reloads, and the graph starts again from the new file.
TEST_F(Behavior3DTest, StartsAgainWhenItsFileReloads) {
    const nodes3d::Node3D root = place("house.glb");
    const Behavior3D behavior = behaviorOf(root);
    listen(behavior);
    behavior.setVariable("speed", Value::fromFloat(9.0));

    test::GltfFiles::File file = test::BehaviorModel::file();
    file.document["extensions"]["KHR_interactivity"]["graphs"][0]["events"][0]["values"]["height"]["value"] = {5.0};
    app.package().setFile("content/house.glb", test::GltfFiles::glb(file));
    EXPECT_EQ(app.engine().getAssets().reload("house.glb"), (assets::Manager::Reload{.inPlace = 1}));
    EXPECT_EQ(behavior.getVariable("speed"), Value::fromFloat(2.5));
    behavior.emit("door:open");
    app.frames(1);
    EXPECT_EQ(root.find("House/Door").getPosition().y, 5.0F);
    EXPECT_EQ(heard.size(), 1U) << "The listeners of the app stay.";
}

// An operation of an extension runs only in the graphs that start while the registry holds it, and reaches the copy that ran it.
TEST_F(Behavior3DTest, RunsTheOperationsOfExtensions) {
    const nodes3d::Node3D silent = place("custom.glb");
    listen(behaviorOf(silent));
    behaviorOf(silent).emit("go");
    app.frames(1);
    EXPECT_TRUE(heard.empty()) << "A node of an operation that nobody added does nothing.";

    std::optional<nodes3d::Node3D> reached;
    // clang-format off
    core::Connection connection = graphics().getBehaviorOperations().add("VENDOR_test", "test/run", [this, &reached](nodes3d::BehaviorSetup3D& setup) {
        setup.addInput("amount", Value::Type::Float);
        setup.addInput("node", Value::Type::Ref);
        setup.addOutput("result", Value::Type::Float);
        setup.addEntry("in");
        setup.addFlow("out");
        return std::make_unique<Doubling>(graphics(), reached);
    });
    // clang-format on
    const nodes3d::Node3D root = place("custom.glb");
    listen(behaviorOf(root));
    behaviorOf(root).emit("go");
    app.frames(1);
    ASSERT_EQ(heard.size(), 1U);
    EXPECT_EQ(heard[0].values, std::vector<Value>{Value::fromFloat(6.0)});
    EXPECT_EQ(reached, root);

    connection.disconnect();
    EXPECT_EQ(graphics().getBehaviorOperations().find("VENDOR_test", "test/run"), nullptr);
}

} // namespace haylen::graphics3d
