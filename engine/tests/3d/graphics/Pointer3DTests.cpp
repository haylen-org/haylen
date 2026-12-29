#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <numbers>
#include <vector>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/Pointer3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "support/DrawingScene.hpp"
#include "support/UiFixture.hpp"

namespace haylen::graphics3d {

// Shows a box of 1 meter on a node below the one with the `pointer3d` component, in a world that a scene draws in every frame through a camera 5 meters in front of it, and gives it the input of the person.
class Pointer3DTest : public ::testing::Test, public test::UiFixture {
  protected:
    using Kind = Pointer3D::Kind;
    using Type = platform::Event::Type;

    void SetUp() override {
        ASSERT_TRUE(getFixture().readShaders3D());
        camera.position = {0.0F, 0.0F, 5.0F};
        world = graphics().getRenderWorld(*nodesWorld);
        addCrate();
        // clang-format off
        getEngine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this](core::Engine& engine) {
            engine.getService<Renderer3D>().render(world, camera);
        }));
        // clang-format on
    }

    [[nodiscard]] Graphics3DPlugin& graphics() {
        return getEngine().getService<Graphics3DPlugin>();
    }

    void addCrate() {
        const std::shared_ptr<nodes3d::NodeTree3D> tree = nodesWorld->getTree<nodes3d::NodeTree3D>();
        crate = tree->add({});
        lid = tree->add(crate, {});
        graphics().setMesh(lid.addComponent(graphics().getMeshType()), Mesh3D::create(getEngine().getGraphics(), Primitives3D::box({}), {.pickable = true}), {Material3D::create()});
    }

    // Adds the component with its options, keeps every event that it hears and plays the frames that show the box.
    Pointer3D listen(const core::Json& options = core::Json::object()) {
        const Pointer3D pointer(crate.addComponent(graphics().getPointerType(), options));
        for (std::size_t kind = 0; kind < Pointer3D::kKindCount; ++kind) {
            static_cast<void>(pointer.onEvent(static_cast<Kind>(kind), [this](const Pointer3D::Event& event) { heard.push_back(event); }, {.owner = owner.getLifetime()}));
        }

        frames(3);
        return pointer;
    }

    // Where a point of the world shows on the screen, in the units of the GUIs of the screen.
    [[nodiscard]] math::Vec2 show(math::Vec3 point) {
        const math::Rect2D area = getEngine().getService<graphics::Viewport>().getVisibleRect();
        const math::Vec3 shown = camera.project(point, area);
        return math::Vec2{shown.x, shown.y} - area.getMin();
    }

    void mouse(Type type, math::Vec3 point) {
        pointer(type, show(point));
        frames(2);
    }

    void finger(Type type, std::uint64_t id, math::Vec3 point) {
        touch(type, id, show(point));
        frames(2);
    }

    // Returns the kinds heard since the last call.
    [[nodiscard]] std::vector<Kind> takeKinds() {
        std::vector<Kind> kinds;
        std::ranges::transform(heard, std::back_inserter(kinds), &Pointer3D::Event::kind);
        heard.clear();
        return kinds;
    }

    [[nodiscard]] const Pointer3D::Event& findLast(Kind kind) const {
        const auto found = std::find_if(heard.rbegin(), heard.rend(), [kind](const Pointer3D::Event& event) { return event.kind == kind; });
        return found != heard.rend() ? *found : none;
    }

    static constexpr math::Vec3 kFront{0.0F, 0.0F, 0.5F};

    std::shared_ptr<nodes::World> nodesWorld = getEngine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<RenderWorld3D> world;
    Camera3D camera;
    nodes3d::Node3D crate;
    nodes3d::Node3D lid;
    core::LifetimeSource owner;
    std::vector<Pointer3D::Event> heard;
    Pointer3D::Event none{};
};

// The component hears the mouse over the node below it, counts the clicks that follow each other, leaves the mouse to the gameplay, and tells that the mouse left once the camera turns away from under it or a GUI covers it.
TEST_F(Pointer3DTest, HearsTheMouseOverWhatItsNodesShow) {
    const Pointer3D pointer = listen();
    mouse(Type::MouseMove, kFront);
    ASSERT_EQ(heard.size(), 1U);
    EXPECT_EQ(heard.front().node, lid);
    EXPECT_NEAR(heard.front().point.z, 0.5F, 1e-3F);
    EXPECT_TRUE(pointer.isHovered());
    EXPECT_FALSE(getEngine().getService<input::Input>().isPointerCaptured());

    for (int count = 1; count <= 2; ++count) {
        mouse(Type::MouseDown, kFront);
        EXPECT_TRUE(pointer.isPressed());
        mouse(Type::MouseUp, kFront);
        EXPECT_EQ(findLast(Kind::Click).clicks, count);
    }

    EXPECT_EQ(takeKinds(), (std::vector{Kind::Enter, Kind::Press, Kind::Release, Kind::Click, Kind::Press, Kind::Release, Kind::Click}));

    camera.position.x = 20.0F;
    frames(3);
    EXPECT_EQ(takeKinds(), std::vector{Kind::Leave});
    camera.position.x = 0.0F;
    frames(3);
    EXPECT_EQ(takeKinds(), std::vector{Kind::Enter});
    static_cast<void>(mount(R"({"kind": "column", "children": [{"kind": "button", "id": "cover", "text": "Cover", "width": 3000, "height": 3000}]})"));
    frames(3);
    EXPECT_EQ(takeKinds(), std::vector{Kind::Leave});
}

// A drag moves the node along its axis in its steps and keeps the mouse from the cameras, goes on while another button goes down and up, does not click, and goes back where it started once the app cancels it, after which the same press moves nothing.
TEST_F(Pointer3DTest, DragsItsNodeAlongAnAxis) {
    const Pointer3D pointer = listen({{"drag", "axis"}, {"direction", {1.0, 0.0, 0.0}}, {"snap", 0.5}});
    mouse(Type::MouseMove, kFront);
    mouse(Type::MouseDown, kFront);
    mouse(Type::MouseMove, {1.1F, 0.3F, 0.5F});
    EXPECT_EQ(crate.getWorldPosition(), (math::Vec3{1.0F, 0.0F, 0.0F}));
    EXPECT_TRUE(pointer.isDragging());
    EXPECT_TRUE(getEngine().getService<input::Input>().isPointerCaptured());
    EXPECT_FALSE(getEngine().getService<input::Input>().isScrollCaptured());
    EXPECT_EQ(findLast(Kind::Drag).travel, (math::Vec3{1.0F, 0.0F, 0.0F}));
    mouse(Type::MouseUp, {1.1F, 0.3F, 0.5F});
    EXPECT_FALSE(findLast(Kind::DragEnd).cancelled);
    const std::vector<Kind> kinds = takeKinds();
    EXPECT_EQ(std::ranges::count(kinds, Kind::Click), 0);

    mouse(Type::MouseDown, {1.1F, 0.0F, 0.5F});
    mouse(Type::MouseMove, {0.6F, 0.0F, 0.5F});
    UiFixture::pointer(Type::MouseDown, show({0.6F, 0.0F, 0.5F}), input::MouseButton::Right);
    UiFixture::pointer(Type::MouseUp, show({0.6F, 0.0F, 0.5F}), input::MouseButton::Right);
    mouse(Type::MouseMove, {-0.9F, 0.0F, 0.5F});
    EXPECT_EQ(crate.getWorldPosition(), (math::Vec3{-1.0F, 0.0F, 0.0F}));
    pointer.cancel();
    EXPECT_TRUE(findLast(Kind::DragEnd).cancelled);
    EXPECT_TRUE(findLast(Kind::Release).cancelled);
    mouse(Type::MouseMove, {0.0F, 0.0F, 0.5F});
    EXPECT_EQ(crate.getWorldPosition(), (math::Vec3{1.0F, 0.0F, 0.0F}));
}

// A node whose parent is squashed to nothing has no place to go to, so its drag goes on without moving it, and the node goes where the drag took it once the parent has room again.
TEST_F(Pointer3DTest, GoesOnWithADragWhileTheParentIsSquashed) {
    nodes3d::Node3D holder = nodesWorld->getTree<nodes3d::NodeTree3D>()->add({});
    crate.setParent(holder);
    const Pointer3D pointer = listen({{"drag", "axis"}, {"direction", {1.0, 0.0, 0.0}}, {"snap", 0.5}});
    mouse(Type::MouseMove, kFront);
    mouse(Type::MouseDown, kFront);
    mouse(Type::MouseMove, {0.6F, 0.0F, 0.5F});
    holder.setScale({0.0F, 0.0F, 0.0F});
    mouse(Type::MouseMove, {1.1F, 0.0F, 0.5F});
    EXPECT_TRUE(pointer.isDragging());
    holder.setScale({1.0F, 1.0F, 1.0F});
    mouse(Type::MouseMove, {1.6F, 0.0F, 0.5F});
    EXPECT_EQ(crate.getWorldPosition(), (math::Vec3{1.5F, 0.0F, 0.0F}));
}

// The app aims with a locked mouse, whose movements turn the view and never end what the aim holds.
TEST_F(Pointer3DTest, GoesOnWithADragAsTheOriginOfTheTreeMoves) {
    static_cast<void>(listen({{"drag", "axis"}, {"direction", {1.0, 0.0, 0.0}}}));
    mouse(Type::MouseMove, kFront);
    mouse(Type::MouseDown, kFront);
    mouse(Type::MouseMove, {1.0F, 0.0F, 0.5F});
    constexpr math::DVec3 kOffset{640.0, 0.0, -64.0};
    nodesWorld->getTree<nodes3d::NodeTree3D>()->shiftOrigin(kOffset);
    camera.shiftOrigin(kOffset);
    mouse(Type::MouseMove, kOffset.rebase(math::Vec3{2.0F, 0.0F, 0.5F}));
    EXPECT_NEAR(crate.getWorldPosition().x, -638.0F, 1e-2F);
    EXPECT_NEAR(findLast(Kind::Drag).travel.x, 2.0F, 1e-2F);
    EXPECT_NEAR(findLast(Kind::Drag).point.x, -638.0F, 1e-2F);
}

TEST_F(Pointer3DTest, KeepsTheDragOfAnAimWhileTheLockedMouseMoves) {
    static_cast<void>(listen({{"drag", "view"}}));
    getEngine().getWindow().setMouseMode(platform::Window::MouseMode::Locked, {}, {});
    frames(2);
    ASSERT_EQ(getEngine().getWindow().getMouseMode(), platform::Window::MouseMode::Locked);
    ui::PointerEvent event{.kind = ui::PointerEvent::Kind::Down};
    EXPECT_TRUE(world->point(event, {.origin = camera.position, .direction = math::Vec3::forward()}, {}));
    mouse(Type::MouseMove, {0.3F, 0.0F, 0.5F});
    event.kind = ui::PointerEvent::Kind::Move;
    EXPECT_TRUE(world->point(event, {.origin = camera.position, .direction = math::Vec3{1.0F, 0.0F, -4.5F}.getNormalized()}, {}));
    EXPECT_NEAR(crate.getWorldPosition().x, 1.0F, 1e-3F);
}

// Two fingers tell how far apart they moved, how far they turned and where their middle went, and lifting them clicks nothing.
TEST_F(Pointer3DTest, PinchesWithTwoFingers) {
    static_cast<void>(listen({{"pinch", true}, {"drag", "view"}}));
    finger(Type::TouchBegan, 1, {-0.2F, 0.0F, 0.5F});
    finger(Type::TouchBegan, 2, {0.2F, 0.0F, 0.5F});
    finger(Type::TouchMoved, 2, {0.6F, 0.0F, 0.5F});
    EXPECT_NEAR(findLast(Kind::Pinch).scale, 2.0F, 0.02F);
    EXPECT_NEAR(findLast(Kind::Pinch).travel.x, 0.2F, 0.01F);
    finger(Type::TouchMoved, 2, {-0.2F, 0.4F, 0.5F});
    EXPECT_NEAR(findLast(Kind::Pinch).scale, 1.0F, 0.02F);
    EXPECT_NEAR(findLast(Kind::Pinch).rotation, std::numbers::pi_v<float> / 2.0F, 0.02F);
    EXPECT_EQ(crate.getWorldPosition(), math::Vec3{});

    // Fingers that meet in one point keep the scale, so an app that sizes a node by it never squashes it flat.
    finger(Type::TouchMoved, 2, {-0.2F, 0.0F, 0.5F});
    EXPECT_NEAR(findLast(Kind::Pinch).scale, 1.0F, 0.02F);
    EXPECT_NEAR(findLast(Kind::Pinch).rotation, std::numbers::pi_v<float> / 2.0F, 0.02F);

    finger(Type::TouchEnded, 2, {-0.2F, 0.4F, 0.5F});
    finger(Type::TouchEnded, 1, {-0.2F, 0.0F, 0.5F});
    const std::vector<Kind> kinds = takeKinds();
    EXPECT_EQ(std::ranges::count(kinds, Kind::PinchEnd), 1);
    EXPECT_EQ(std::ranges::count(kinds, Kind::Click), 0);
    EXPECT_EQ(std::ranges::count(kinds, Kind::Release), 2);
}

// A press held still brings one long press and no click, and a node that goes off under a press ends it as cancelled, also when its own listener removes it or when it goes in the middle of a drag.
TEST_F(Pointer3DTest, EndsThePressesThatNeverClick) {
    const Pointer3D pointer = listen();
    finger(Type::TouchBegan, 1, kFront);
    frames(40);
    finger(Type::TouchEnded, 1, kFront);
    EXPECT_EQ(takeKinds(), (std::vector{Kind::Press, Kind::LongPress, Kind::Release}));

    finger(Type::TouchBegan, 2, kFront);
    crate.setEnabled(false);
    frames(3);
    EXPECT_TRUE(findLast(Kind::Release).cancelled);
    EXPECT_FALSE(pointer.isPressed());
    finger(Type::TouchEnded, 2, kFront);
    crate.setEnabled(true);
    frames(3);
    heard.clear();

    static_cast<void>(pointer.onEvent(Kind::Press, [this](const Pointer3D::Event&) { crate.destroy(); }, {.owner = owner.getLifetime()}));
    finger(Type::TouchBegan, 3, kFront);
    finger(Type::TouchEnded, 3, kFront);
    EXPECT_EQ(takeKinds(), std::vector{Kind::Press});

    addCrate();
    static_cast<void>(listen({{"drag", "view"}}));
    mouse(Type::MouseMove, kFront);
    mouse(Type::MouseDown, kFront);
    mouse(Type::MouseMove, {0.5F, 0.0F, 0.5F});
    EXPECT_EQ(findLast(Kind::Drag).node, lid);
    crate.destroy();
    mouse(Type::MouseMove, {1.0F, 0.0F, 0.5F});
    EXPECT_EQ(getEngine().getError(), nullptr);
}

} // namespace haylen::graphics3d
