#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <numbers>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/graphics/Pointer2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/ScreenPointers.hpp"
#include "haylen/nodes/World.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "support/AllocationTracker.hpp"
#include "support/DrawingScene.hpp"
#include "support/UiFixture.hpp"

namespace haylen::graphics2d {

// Shows a crate of 100 units with a lid on a node below it, in a tree that a scene draws in every frame through a camera, and gives it the input of the person.
class Pointer2DTest : public ::testing::Test, public test::UiFixture {
  protected:
    using Kind = Pointer2D::Kind;
    using Type = platform::Event::Type;

    void SetUp() override {
        crate = addSquare({}, {.name = "crate"}, 100.0F);
        lid = addSquare(crate, {.name = "lid", .position = {80.0F, 0.0F}}, 40.0F);
        // clang-format off
        getEngine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this](core::Engine& engine) {
            Renderer2D& renderer = engine.getService<Renderer2D>();
            renderer.beginWorld(camera, options);
            if (clip) {
                renderer.pushClip(*clip);
            }

            static_cast<void>(graphics().drawTree(*tree));
            hasView = engine.getService<nodes::ScreenPointers>().getLast() != nullptr;
            if (clip) {
                renderer.popClip();
            }
        }));
        // clang-format on
    }

    [[nodiscard]] Graphics2DPlugin& graphics() {
        return getEngine().getService<Graphics2DPlugin>();
    }

    nodes2d::Node2D addSquare(const nodes2d::Node2D& parent, const nodes2d::NodeProperties2D& properties, float size) {
        nodes2d::Node2D node = parent.isValid() ? tree->add(parent, properties) : tree->add(properties);
        graphics().setTexture(node.addComponent(graphics().getSpriteType(), {{"size", {size, size}}}), getEngine().getGraphics().getWhiteTexture());
        return node;
    }

    // Adds the component with its options, keeps every event that it hears and plays the frames that show the nodes.
    Pointer2D listen(const nodes2d::Node2D& node, const core::Json& values = core::Json::object()) {
        const Pointer2D pointer(node.addComponent(graphics().getPointerType(), values));
        for (std::size_t kind = 0; kind < Pointer2D::kKindCount; ++kind) {
            static_cast<void>(pointer.onEvent(static_cast<Kind>(kind), [this](const Pointer2D::Event& event) { heard.push_back(event); }, {.owner = owner.getLifetime()}));
        }

        frames(3);
        return pointer;
    }

    // Where a point of the world shows on the screen, in the units of the GUIs of the screen.
    [[nodiscard]] math::Vec2 show(math::Vec2 point) {
        const math::Rect2D area = getEngine().getService<graphics::Viewport>().getVisibleRect();
        return camera.worldToScreen(point, area) - area.getMin();
    }

    void mouse(Type type, math::Vec2 point) {
        pointer(type, show(point));
        frames(2);
    }

    void click(math::Vec2 point) {
        mouse(Type::MouseMove, point);
        mouse(Type::MouseDown, point);
        mouse(Type::MouseUp, point);
    }

    void finger(Type type, std::uint64_t id, math::Vec2 point) {
        touch(type, id, show(point));
        frames(2);
    }

    // Returns the kinds heard since the last call.
    [[nodiscard]] std::vector<Kind> takeKinds() {
        std::vector<Kind> kinds;
        std::ranges::transform(heard, std::back_inserter(kinds), &Pointer2D::Event::kind);
        heard.clear();
        return kinds;
    }

    [[nodiscard]] const Pointer2D::Event& findLast(Kind kind) const {
        const auto found = std::find_if(heard.rbegin(), heard.rend(), [kind](const Pointer2D::Event& event) { return event.kind == kind; });
        return found != heard.rend() ? *found : none;
    }

    // The name of the node that the last click met, or an empty one without a click since the last call.
    [[nodiscard]] std::string takeClicked() {
        const nodes2d::Node2D node = findLast(Kind::Click).node;
        heard.clear();
        return node.isValid() ? node.getName() : std::string();
    }

    std::shared_ptr<nodes::World> nodesWorld = getEngine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<nodes2d::NodeTree2D> tree = nodesWorld->getTree<nodes2d::NodeTree2D>();
    Camera2D camera;
    Renderer2D::CanvasOptions options;
    std::optional<math::Rect2D> clip;
    nodes2d::Node2D crate;
    nodes2d::Node2D lid;
    core::LifetimeSource owner;
    std::vector<Pointer2D::Event> heard;
    // Whether the canvas of the tree stood on the screen for the pointers as it drew.
    bool hasView = false;
    Pointer2D::Event none{};
};

// The component hears the mouse over its node and the one below it, by the node that the mouse met, counts the clicks that follow each other, leaves the mouse to the gameplay, and tells that the mouse left once the camera moves from under it or a GUI covers it.
TEST_F(Pointer2DTest, HearsTheMouseOverWhatItsNodesDraw) {
    camera.setZoom({2.0F, 2.0F});
    camera.rotation = 0.4F;
    const Pointer2D pointer = listen(crate);
    mouse(Type::MouseMove, {80.0F, 5.0F});
    ASSERT_EQ(heard.size(), 1U);
    EXPECT_EQ(heard.front().node, lid);
    EXPECT_NEAR(heard.front().point.x, 80.0F, 0.01F);
    EXPECT_NEAR(heard.front().point.y, 5.0F, 0.01F);
    EXPECT_TRUE(pointer.isHovered());
    EXPECT_FALSE(getEngine().getService<input::Input>().isPointerCaptured());

    for (int count = 1; count <= 2; ++count) {
        mouse(Type::MouseDown, {80.0F, 5.0F});
        EXPECT_TRUE(pointer.isPressed());
        mouse(Type::MouseUp, {80.0F, 5.0F});
        EXPECT_EQ(findLast(Kind::Click).clicks, count);
    }

    EXPECT_EQ(takeKinds(), (std::vector{Kind::Enter, Kind::Press, Kind::Release, Kind::Click, Kind::Press, Kind::Release, Kind::Click}));

    camera.position.x = 2000.0F;
    frames(3);
    EXPECT_EQ(takeKinds(), std::vector{Kind::Leave});
    camera.position.x = 0.0F;
    frames(3);
    EXPECT_EQ(takeKinds(), std::vector{Kind::Enter});
    static_cast<void>(mount(R"({"kind": "column", "children": [{"kind": "button", "id": "cover", "text": "Cover", "width": 3000, "height": 3000}]})"));
    frames(3);
    EXPECT_EQ(takeKinds(), std::vector{Kind::Leave});
}

// The component that draws over the others takes the click, by the layers, the depth or the y that the canvas sorts by, and a component inside another one takes the clicks on its own nodes. What the clip of the canvas or a hidden node leaves out takes none, and nodes without a component let the click through.
TEST_F(Pointer2DTest, HandsAClickToTheComponentThatDrawsOverTheOthers) {
    static_cast<void>(listen(crate));
    nodes2d::Node2D stone = addSquare({}, {.name = "stone", .position = {20.0F, 10.0F}}, 100.0F);
    static_cast<void>(listen(stone));
    static_cast<void>(addSquare({}, {.name = "cloud", .layer = 9}, 400.0F));
    click({20.0F, 10.0F});
    EXPECT_EQ(takeClicked(), "stone");

    crate.setLayer(1);
    click({20.0F, 10.0F});
    EXPECT_EQ(takeClicked(), "crate");
    crate.setLayer(0);

    options.sort = Renderer2D::SortMode::Depth;
    crate.setDepth(3.0F);
    click({20.0F, 10.0F});
    EXPECT_EQ(takeClicked(), "crate");

    options.sort = Renderer2D::SortMode::Y;
    crate.setPosition({0.0F, 4.0F});
    click({20.0F, 10.0F});
    EXPECT_EQ(takeClicked(), "stone");

    stone.setVisible(false);
    click({20.0F, 10.0F});
    EXPECT_EQ(takeClicked(), "crate");
    clip = math::Rect2D{-50.0F, -50.0F, 60.0F, 200.0F};
    click({20.0F, 10.0F});
    EXPECT_EQ(takeClicked(), "");
    clip.reset();

    static_cast<void>(listen(lid));
    click({80.0F, 4.0F});
    EXPECT_EQ(findLast(Kind::Click).node, lid);
    EXPECT_EQ(std::ranges::count(takeKinds(), Kind::Click), 1);
}

// A button of the interface over two nodes takes the clicks that land on it, while beside it the node that draws over the other hears them, and the one below never does.
TEST_F(Pointer2DTest, LeavesTheInterfaceTheClicksOnItsButtons) {
    const auto gui = mount(R"({"kind": "button", "id": "play", "text": "Play", "width": 200, "height": 100})");
    frames(3);
    const math::Vec2 middle = getBounds(*gui, "play").getCenter();
    const math::Rect2D area = getEngine().getService<graphics::Viewport>().getVisibleRect();
    const math::Vec2 under = camera.screenToWorld(middle + area.getMin(), area);
    const nodes2d::Node2D floor = addSquare({}, {.name = "floor", .position = under}, 400.0F);
    static_cast<void>(listen(floor));
    static_cast<void>(listen(addSquare({}, {.name = "table", .position = under}, 400.0F)));

    click(under);
    EXPECT_EQ(countEvents("play:click"), 1U);
    EXPECT_TRUE(takeKinds().empty());
    click(under + math::Vec2{0.0F, 120.0F});
    EXPECT_EQ(countEvents("play:click"), 1U);
    EXPECT_EQ(std::ranges::count(heard, Kind::Click, &Pointer2D::Event::kind), 1);
    EXPECT_EQ(takeClicked(), "table");
}

// A tree of a thousand nodes without the component gives the pointers no canvas to look through, so a mouse that moves over it walks no node and allocates nothing, until one node of it hears.
TEST_F(Pointer2DTest, CostsNothingWithoutTheComponent) {
    for (int index = 0; index < 1000; ++index) {
        static_cast<void>(addSquare({}, {.position = {static_cast<float>(index % 40) * 20.0F, static_cast<float>(index / 40) * 20.0F}}, 16.0F));
    }

    for (int step = 0; step < 10; ++step) {
        mouse(Type::MouseMove, {static_cast<float>(step), 0.0F});
    }

    {
        const test::AllocationTracker tracker;
        mouse(Type::MouseMove, {40.0F, 40.0F});
        EXPECT_EQ(tracker.getAllocations(), 0U);
    }

    EXPECT_FALSE(hasView);
    static_cast<void>(listen(crate));
    EXPECT_TRUE(hasView);
}

// A rectangle or a circle around the node takes the pointer where the node draws nothing, in the space of the node, and keeps the place of the node among the draws.
TEST_F(Pointer2DTest, HearsByAShapeOfItsOwn) {
    const nodes2d::Node2D door = tree->add({.name = "door", .position = {300.0F, 0.0F}, .rotation = std::numbers::pi_v<float> / 2.0F});
    nodes::Component component = listen(door, {{"shape", "rect"}, {"offset", {50.0, 0.0}}, {"size", {100.0, 20.0}}}).getComponent();
    click({300.0F, 80.0F});
    EXPECT_EQ(takeClicked(), "door");
    click({380.0F, 0.0F});
    EXPECT_EQ(takeClicked(), "");

    component.set("shape", core::Variant::of(std::string("circle")));
    click({300.0F, 95.0F});
    EXPECT_EQ(takeClicked(), "door");
    click({345.0F, 95.0F});
    EXPECT_EQ(takeClicked(), "");
    component.set("shape", core::Variant::of(std::string("content")));
    click({300.0F, 0.0F});
    EXPECT_EQ(takeClicked(), "") << "A node that draws nothing has no content.";
    EXPECT_THROW(component.set("size", core::Variant::of(math::Vec2{0.0F, 4.0F})), std::invalid_argument);
}

// A drag moves the node along its axis in its steps and keeps the mouse from the gameplay, does not click, and goes back where it started once the app cancels it.
TEST_F(Pointer2DTest, DragsItsNodeAlongAnAxis) {
    const Pointer2D pointer = listen(crate, {{"drag", "axis"}, {"direction", {2.0, 0.0}}, {"snap", 25.0}});
    mouse(Type::MouseMove, {});
    mouse(Type::MouseDown, {});
    mouse(Type::MouseMove, {55.0F, 30.0F});
    EXPECT_EQ(crate.getWorldPosition(), (math::Vec2{50.0F, 0.0F}));
    EXPECT_TRUE(pointer.isDragging());
    EXPECT_TRUE(getEngine().getService<input::Input>().isPointerCaptured());
    EXPECT_EQ(findLast(Kind::Drag).travel, (math::Vec2{50.0F, 0.0F}));
    mouse(Type::MouseUp, {55.0F, 30.0F});
    EXPECT_FALSE(findLast(Kind::DragEnd).cancelled);
    EXPECT_EQ(std::ranges::count(takeKinds(), Kind::Click), 0);

    mouse(Type::MouseDown, {55.0F, 0.0F});
    mouse(Type::MouseMove, {135.0F, 0.0F});
    EXPECT_EQ(crate.getWorldPosition(), (math::Vec2{125.0F, 0.0F}));
    pointer.cancel();
    EXPECT_TRUE(findLast(Kind::DragEnd).cancelled);
    EXPECT_TRUE(findLast(Kind::Release).cancelled);
    EXPECT_EQ(crate.getWorldPosition(), (math::Vec2{50.0F, 0.0F}));
}

// Two fingers tell how far apart they moved, how far they turned, clockwise as the rotation of a node, and where their middle went, and lifting them clicks nothing.
TEST_F(Pointer2DTest, PinchesWithTwoFingers) {
    static_cast<void>(listen(crate, {{"pinch", true}, {"drag", "view"}}));
    finger(Type::TouchBegan, 1, {-20.0F, 0.0F});
    finger(Type::TouchBegan, 2, {20.0F, 0.0F});
    finger(Type::TouchMoved, 2, {60.0F, 0.0F});
    EXPECT_NEAR(findLast(Kind::Pinch).scale, 2.0F, 0.02F);
    EXPECT_NEAR(findLast(Kind::Pinch).travel.x, 20.0F, 0.5F);
    finger(Type::TouchMoved, 2, {-20.0F, 40.0F});
    EXPECT_NEAR(findLast(Kind::Pinch).rotation, std::numbers::pi_v<float> / 2.0F, 0.02F);
    EXPECT_EQ(crate.getWorldPosition(), math::Vec2{});
    finger(Type::TouchEnded, 2, {-20.0F, 40.0F});
    finger(Type::TouchEnded, 1, {-20.0F, 0.0F});
    const std::vector<Kind> kinds = takeKinds();
    EXPECT_EQ(std::ranges::count(kinds, Kind::PinchEnd), 1);
    EXPECT_EQ(std::ranges::count(kinds, Kind::Click), 0);
}

// A press held still brings one long press and no click, and a node that goes under a press ends it as cancelled, also when its own listener removes it.
TEST_F(Pointer2DTest, EndsThePressesThatNeverClick) {
    const Pointer2D pointer = listen(crate);
    finger(Type::TouchBegan, 1, {});
    frames(40);
    finger(Type::TouchEnded, 1, {});
    EXPECT_EQ(takeKinds(), (std::vector{Kind::Press, Kind::LongPress, Kind::Release}));

    finger(Type::TouchBegan, 2, {});
    crate.setEnabled(false);
    frames(3);
    EXPECT_TRUE(findLast(Kind::Release).cancelled);
    EXPECT_FALSE(pointer.isPressed());
    finger(Type::TouchEnded, 2, {});
    crate.setEnabled(true);
    frames(3);
    heard.clear();

    static_cast<void>(pointer.onEvent(Kind::Press, [this](const Pointer2D::Event&) { crate.destroy(); }, {.owner = owner.getLifetime()}));
    finger(Type::TouchBegan, 3, {});
    finger(Type::TouchEnded, 3, {});
    EXPECT_EQ(takeKinds(), std::vector{Kind::Press});
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// An aim of the app, such as the cursor of a gamepad, hovers and clicks at a point of the world without a place on the screen.
TEST_F(Pointer2DTest, HearsAnAimOfTheApp) {
    const Pointer2D pointer = listen(crate);
    ui::PointerEvent aim{.id = 7, .kind = ui::PointerEvent::Kind::Move};
    EXPECT_TRUE(graphics().point(*tree, aim, {10.0F, 0.0F}));
    EXPECT_TRUE(pointer.isHovered());
    aim.kind = ui::PointerEvent::Kind::Down;
    EXPECT_TRUE(graphics().point(*tree, aim, {10.0F, 0.0F}));
    aim.kind = ui::PointerEvent::Kind::Up;
    EXPECT_TRUE(graphics().point(*tree, aim, {11.0F, 0.0F}));
    aim.kind = ui::PointerEvent::Kind::Move;
    EXPECT_FALSE(graphics().point(*tree, aim, {500.0F, 0.0F}));
    EXPECT_EQ(takeKinds(), (std::vector{Kind::Enter, Kind::Press, Kind::Release, Kind::Click, Kind::Leave}));
}

} // namespace haylen::graphics2d
