#include <gtest/gtest.h>

#include <algorithm>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/VariantJson.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/GuiPanel3D.hpp"
#include "haylen/3d/graphics/GuiPanels3DClient.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/GuisClient.hpp"
#include "haylen/ui/InteractionState.hpp"
#include "haylen/ui/Surface.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/input/GestureArena.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "haylen/xr/RuntimesClient.hpp"
#include "haylen/xr/Session.hpp"
#include "haylen/xr/Xr.hpp"
#include "support/DrawingScene.hpp"
#include "support/Owners.hpp"
#include "support/TestXrRuntime.hpp"
#include "support/UiFixture.hpp"

namespace haylen::graphics3d {

// Shows a panel with GUIs in a render world that a scene draws in every frame through a camera 2 meters in front of the panel, and gives it the input of the person.
class GuiPanel3DTest : public ::testing::Test, public test::UiFixture {
  protected:
    using Kind = ui::PointerEvent::Kind;

    static constexpr std::string_view kTwoButtons = R"({"kind": "column", "children": [{"kind": "button", "id": "one", "text": "One", "autofocus": true}, {"kind": "button", "id": "two", "text": "Two"}]})";

    void SetUp() override {
        ASSERT_TRUE(getFixture().readShaders3D());
        camera.position = {0.0F, 0.0F, 2.0F};
        // clang-format off
        getEngine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this](core::Engine& engine) {
            engine.getService<Renderer3D>().render(world, camera);
        }));
        // clang-format on
    }

    // The engine asks a runtime until the runtime leaves or the engine stops, and the runtime of the test ends before the engine, so it leaves first.
    void TearDown() override {
        if (added) {
            getEngine().getClient<xr::RuntimesClient>().remove(*added);
        }
    }

    [[nodiscard]] Graphics3DPlugin& graphics() {
        return getEngine().getService<Graphics3DPlugin>();
    }

    [[nodiscard]] std::shared_ptr<GuiPanel3D> add(const GuiPanel3D::Options& options) {
        std::shared_ptr<GuiPanel3D> panel = graphics().createGuiPanel(options);
        world->addPart(panel);
        return panel;
    }

    // Mounts the two buttons on the panel and plays the frames that lay them out and give the panel its resolution.
    std::shared_ptr<ui::Gui> mountButtons(const GuiPanel3D& panel) {
        std::shared_ptr<ui::Gui> gui = getUi().createGui(core::Json::parse(kTwoButtons));
        getUi().mount(gui, *panel.getSurface());
        frames(4);
        return gui;
    }

    // Where the middle of a node of a GUI on the panel shows on the screen, in the units of the GUIs of the screen.
    [[nodiscard]] math::Vec2 getScreenCenter(const GuiPanel3D& panel, const ui::Gui& gui, std::string_view id) {
        const std::optional<math::Vec2> shown = panel.getScreenPoint(getBounds(gui, id).getCenter());
        if (!shown) {
            throw std::logic_error("No view on the screen shows the panel.");
        }

        return *shown - getEngine().getService<graphics::Viewport>().getVisibleRect().getMin();
    }

    // The ray from the camera through the middle of a node of a GUI on the panel.
    [[nodiscard]] math::Ray3D getRay(const GuiPanel3D& panel, const ui::Gui& gui, std::string_view id) {
        const math::Vec3 toward = panel.getWorldPoint(getBounds(gui, id).getCenter()) - camera.position;
        return {.origin = camera.position, .direction = toward.getNormalized()};
    }

    [[nodiscard]] static bool hasFocus(const ui::Gui& gui, std::string_view id) {
        return getComponent(gui, id).getInteraction().has(ui::InteractionState::State::Focused);
    }

    [[nodiscard]] std::optional<platform::AccessibilityElement> findButton(std::string_view label) {
        const auto& elements = getEngine().getAccessibility().getElements();
        const auto found = std::ranges::find_if(elements, [label](const platform::AccessibilityElement& element) { return element.role == platform::AccessibilityElement::Role::Button && element.label == label; });
        return found != elements.end() ? std::optional(*found) : std::nullopt;
    }

    std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
    Camera3D camera;
    test::TestXrRuntime runtime;
    std::optional<HaylenHandle> added;
};

// The surface keeps its units and takes more pixels as the camera comes closer, stops drawing while no view shows it, and a fixed resolution stays as it is.
TEST_F(GuiPanel3DTest, TakesTheResolutionThatTheViewsShow) {
    const std::shared_ptr<GuiPanel3D> panel = add({.size = {1.6F, 0.9F}, .unitsPerMeter = 400.0F});
    static_cast<void>(mountButtons(*panel));
    const ui::Surface& surface = *panel->getSurface();
    const float close = surface.getScale();
    EXPECT_NEAR(surface.getSize().x, 640.0F, 1.0F);
    EXPECT_NEAR(surface.getSize().y, 360.0F, 1.0F);
    EXPECT_TRUE(surface.isVisible());

    camera.position.z = 8.0F;
    frames(4);
    EXPECT_LT(surface.getScale(), close * 0.5F);
    EXPECT_NEAR(surface.getSize().x, 640.0F, 1.0F);

    camera.position.z = -2.0F;
    frames(4);
    EXPECT_FALSE(surface.isVisible());
    EXPECT_FALSE(panel->getScreenPoint({}).has_value());

    camera.position.z = 2.0F;
    GuiPanel3D::Options fixed = panel->getOptions();
    fixed.resolution = 2.0F;
    panel->setOptions(fixed);
    frames(4);
    EXPECT_EQ(surface.getPixelSize(), (math::Vec2{1280.0F, 720.0F}));
    EXPECT_TRUE(surface.isVisible());

    fixed.resolution = 0.0F;
    fixed.maxSide = 64;
    panel->setOptions(fixed);
    frames(4);
    EXPECT_LE(surface.getPixelSize().x, 64.0F);
}

// The mouse of the screen presses the button of the panel where the camera shows it, the press moves the keys to the panel, and a press beside the panel gives them back to the screen.
TEST_F(GuiPanel3DTest, TakesTheMouseThroughTheCameraThatShowsIt) {
    for (const float radius : {0.0F, 1.5F}) {
        SCOPED_TRACE(radius);
        const std::shared_ptr<GuiPanel3D> panel = add({.curveRadius = radius});
        const std::shared_ptr<ui::Gui> gui = mountButtons(*panel);
        clearEvents();
        click(getScreenCenter(*panel, *gui, "two"));
        EXPECT_EQ(findLastEvent("click").id, "two");
        EXPECT_EQ(getUi().getFocusedSurface(), panel->getSurface().get());

        // The first press shows the ring of the focus, and the next one moves it.
        key(input::Key::Up);
        key(input::Key::Up);
        EXPECT_TRUE(hasFocus(*gui, "one"));

        click({1.0F, 1.0F});
        EXPECT_EQ(getUi().getFocusedSurface(), nullptr);
        world->removePart(*panel);
    }
}

// The GUIs of the screen lie over the panels, so a button of the screen over a panel takes the press, and a pointer that no item of the panel takes stays free for the app.
TEST_F(GuiPanel3DTest, LiesUnderTheGuisOfTheScreen) {
    const std::shared_ptr<GuiPanel3D> panel = add({});
    const std::shared_ptr<ui::Gui> gui = mountButtons(*panel);
    const math::Vec2 two = getScreenCenter(*panel, *gui, "two");
    pointer(platform::Event::Type::MouseMove, two);
    frames(2);
    EXPECT_TRUE(getUi().isUsingPointer());

    const std::shared_ptr<ui::Gui> screen = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "cover", "text": "Cover", "width": 3000, "height": 3000}]})");
    frames(2);
    ASSERT_TRUE(getBounds(*screen, "cover").contains(two));
    clearEvents();
    click(two);
    EXPECT_EQ(findLastEvent("click").id, "cover");
    EXPECT_EQ(getUi().getFocusedSurface(), nullptr);
}

// A play area shows the world, so the panels in it take the pointers over it, and what no panel takes stays with the area.
TEST_F(GuiPanel3DTest, TakesThePointersOverAPlayArea) {
    const std::shared_ptr<GuiPanel3D> panel = add({.size = {0.8F, 0.4F}});
    const std::shared_ptr<ui::Gui> gui = mountButtons(*panel);
    const std::shared_ptr<ui::Gui> screen = mount(R"({"kind": "playArea", "id": "game", "width": 1920, "height": 1080})");
    frames(2);
    clearEvents();
    click(getScreenCenter(*panel, *gui, "two"));
    EXPECT_EQ(findLastEvent("click").id, "two");
    EXPECT_EQ(getUi().getFocusedSurface(), panel->getSurface().get());

    click({20.0F, 20.0F});
    EXPECT_EQ(getUi().getFocusedSurface(), nullptr);
    EXPECT_TRUE(hasFocus(*screen, "game"));
}

// A finger on an empty place of a panel leaves nothing behind in its GUIs, so any number of them never keeps a later finger from a button.
TEST_F(GuiPanel3DTest, LetsGoOfThePressesThatNoItemTakes) {
    const std::shared_ptr<GuiPanel3D> panel = add({});
    const std::shared_ptr<ui::Gui> gui = mountButtons(*panel);
    const math::Vec3 empty = panel->getWorldPoint(panel->getSurface()->getSize() - math::Vec2{2.0F, 2.0F});
    const math::Ray3D beside{.origin = camera.position, .direction = (empty - camera.position).getNormalized()};
    ui::PointerEvent event{.kind = Kind::Down, .device = ui::PointerEvent::Device::Touch};
    for (event.id = 1; event.id <= 2 * ui::GestureArena::kMaxPointers; ++event.id) {
        EXPECT_FALSE(world->point(event, beside, {}));
    }

    clearEvents();
    const math::Ray3D ray = getRay(*panel, *gui, "two");
    EXPECT_TRUE(world->point(event, ray, {}));
    frames();
    event.kind = Kind::Up;
    EXPECT_TRUE(world->point(event, ray, {}));
    frames(2);
    EXPECT_EQ(findLastEvent("click").id, "two");
}

// A thing of the world in front of the panel takes the ray, a panel that is not interactive lets it through, and one behind it hears it.
TEST_F(GuiPanel3DTest, HearsOnlyTheRaysThatReachIt) {
    const std::shared_ptr<GuiPanel3D> panel = add({});
    const std::shared_ptr<ui::Gui> gui = mountButtons(*panel);
    const math::Ray3D ray = getRay(*panel, *gui, "two");
    const ui::PointerEvent down{.id = 7, .kind = Kind::Down, .device = ui::PointerEvent::Device::Pen};
    const ui::PointerEvent up{.id = 7, .kind = Kind::Up, .device = ui::PointerEvent::Device::Pen};

    MeshData3D data;
    data.positions = {{-5.0F, -5.0F, 0.0F}, {5.0F, -5.0F, 0.0F}, {5.0F, 5.0F, 0.0F}, {-5.0F, 5.0F, 0.0F}};
    data.indices = {0, 1, 2, 0, 2, 3};
    const math::Mat4 between = math::Mat4::compose({0.0F, 0.0F, 1.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F});
    const MeshInstance3D wall = world->add({.mesh = Mesh3D::create(getEngine().getGraphics(), data, {.pickable = true}), .materials = {Material3D::create()}, .transform = between});
    EXPECT_FALSE(world->point(down, ray, {}));
    world->remove(wall);

    static_cast<void>(add({.size = {4.0F, 4.0F}, .interactive = false, .transform = between}));
    frames(2);
    EXPECT_TRUE(world->point(down, ray, {}));
    EXPECT_TRUE(world->hasPointers());
    frames();
    EXPECT_TRUE(world->point(up, ray, {}));
    frames(2);
    EXPECT_EQ(findLastEvent("click").id, "two");

    // The corner of the panel under the buttons has no item, so the app keeps that press.
    const math::Vec3 corner = panel->getWorldPoint({639.0F, 359.0F});
    EXPECT_FALSE(world->point(down, {.origin = camera.position, .direction = corner - camera.position}, {}));
}

// A panel that opens from a scale of 0 shows and hears no pointer until its transform holds some space, and then takes the presses.
TEST_F(GuiPanel3DTest, OpensFromAScaleOfZero) {
    const std::shared_ptr<GuiPanel3D> panel = add({.transform = math::Mat4::compose({}, math::Quat::identity(), {})});
    const std::shared_ptr<ui::Gui> gui = mountButtons(*panel);
    const ui::PointerEvent down{.id = 7, .kind = Kind::Down, .device = ui::PointerEvent::Device::Pen};
    const math::Ray3D ahead{.origin = camera.position, .direction = {0.0F, 0.0F, -1.0F}};
    EXPECT_FALSE(panel->findPoint(ahead).has_value());
    panel->setTransform(math::Mat4::compose({}, math::Quat::identity(), {1.0F, 0.0F, 1.0F}));
    frames(2);
    EXPECT_FALSE(world->point(down, ahead, {}));

    panel->setTransform(math::Mat4::identity());
    frames(4);
    EXPECT_TRUE(world->point(down, getRay(*panel, *gui, "two"), {}));
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// A press that leaves the button does not click, wherever its ray ends, and neither does one whose device goes away.
TEST_F(GuiPanel3DTest, HoldsAPressUntilItEnds) {
    const std::shared_ptr<GuiPanel3D> panel = add({});
    const std::shared_ptr<ui::Gui> gui = mountButtons(*panel);
    const math::Ray3D ray = getRay(*panel, *gui, "two");
    ui::PointerEvent event{.id = 7, .kind = Kind::Down, .device = ui::PointerEvent::Device::Pen};
    clearEvents();
    for (const Kind end : {Kind::Up, Kind::Leave}) {
        event.kind = Kind::Down;
        ASSERT_TRUE(world->point(event, ray, {}));
        frames();
        event.kind = end;
        const math::Ray3D away{.origin = camera.position, .direction = {0.0F, 0.0F, 1.0F}};
        EXPECT_EQ(world->point(event, away, {}), end == Kind::Up);
        frames(2);
        EXPECT_FALSE(world->hasPointers());
    }

    const std::vector<std::string> heard = getEventNames();
    EXPECT_EQ(std::ranges::count(heard, "click"), 0);
}

// Screen readers find the button of the panel where the camera shows it and press it, and a decorative panel gives them nothing.
TEST_F(GuiPanel3DTest, GivesScreenReadersItsElementsOnTheScreen) {
    const std::shared_ptr<GuiPanel3D> panel = add({.curveRadius = 1.5F});
    const std::shared_ptr<ui::Gui> gui = mountButtons(*panel);
    getEngine().getAccessibility().setTreeEnabled(true);
    frames(3);
    const std::optional<platform::AccessibilityElement> two = findButton("Two");
    ASSERT_TRUE(two.has_value());
    const std::optional<math::Vec2> shown = panel->getScreenPoint(getBounds(*gui, "two").getCenter());
    ASSERT_TRUE(shown.has_value());
    const math::Vec2 expected = getEngine().getService<graphics::Viewport>().toFramebuffer(*shown);
    EXPECT_NEAR(two->box.getCenter().x, expected.x, 2.0F);
    EXPECT_NEAR(two->box.getCenter().y, expected.y, 2.0F);

    getEngine().getAccessibility().perform({.element = two->id});
    frames(2);
    EXPECT_EQ(findLastEvent("click").id, "two");

    GuiPanel3D::Options decorative = panel->getOptions();
    decorative.decorative = true;
    panel->setOptions(decorative);
    frames(3);
    EXPECT_FALSE(findButton("Two").has_value());
}

// The points of the surface and those of the world name each other through the transform of the panel.
TEST_F(GuiPanel3DTest, FindsThePointsOfItsSurfaceInTheWorld) {
    const math::Mat4 transform = math::Mat4::compose({1.0F, 2.0F, -3.0F}, math::Quat::fromAxisAngle(math::Vec3::up(), 0.4F), {2.0F, 2.0F, 2.0F});
    const std::shared_ptr<GuiPanel3D> panel = add({.size = {1.0F, 0.5F}, .unitsPerMeter = 100.0F, .transform = transform});
    const math::Vec3 middle = panel->getWorldPoint({50.0F, 25.0F});
    EXPECT_NEAR(middle.x, 1.0F, 1e-4F);
    EXPECT_NEAR(middle.y, 2.0F, 1e-4F);
    EXPECT_NEAR(middle.z, -3.0F, 1e-4F);

    const math::Vec3 target = panel->getWorldPoint({80.0F, 10.0F});
    const std::optional<math::Vec2> found = panel->findPoint({.origin = {0.0F, 2.0F, 2.0F}, .direction = target - math::Vec3{0.0F, 2.0F, 2.0F}});
    ASSERT_TRUE(found.has_value());
    EXPECT_NEAR(found->x, 80.0F, 1e-2F);
    EXPECT_NEAR(found->y, 10.0F, 1e-2F);
}

// A `guiPanel3d` component shows its panel at its node, keeps its GUIs while its node is off and ends them with it.
TEST_F(GuiPanel3DTest, FollowsItsNodeAsAComponent) {
    const std::shared_ptr<nodes::World> nodesWorld = getEngine().getService<nodes::NodesPlugin>().createWorld();
    world = graphics().getRenderWorld(*nodesWorld);
    const std::shared_ptr<nodes3d::NodeTree3D> tree = nodesWorld->getTree<nodes3d::NodeTree3D>();
    nodes3d::Node3D node = tree->add({.position = {0.2F, 0.0F, 0.0F}});
    nodes::Component component = node.addComponent(graphics().getGuiPanelType(), {{"size", {1.0, 0.5}}, {"curveRadius", 2.0}});
    const std::shared_ptr<GuiPanel3D> panel = graphics().getGuiPanel(component);
    const std::shared_ptr<ui::Gui> gui = mountButtons(*panel);
    EXPECT_EQ(panel->getOptions().size, (math::Vec2{1.0F, 0.5F}));
    EXPECT_EQ(panel->getOptions().curveRadius, 2.0F);
    ASSERT_EQ(world->size(), 1U);
    EXPECT_EQ(world->getInstances().transforms[0].getTranslation(), (math::Vec3{0.2F, 0.0F, 0.0F}));

    click(getScreenCenter(*panel, *gui, "one"));
    EXPECT_EQ(findLastEvent("click").id, "one");

    node.setEnabled(false);
    frames(2);
    EXPECT_EQ(world->size(), 0U);
    EXPECT_TRUE(getUi().isMounted(*gui));
    node.setEnabled(true);
    frames(2);
    EXPECT_EQ(world->size(), 1U);
}

// A plugin of any language mounts a GUI on the panel of a node that it names by its keys.
TEST_F(GuiPanel3DTest, TakesTheGuisOfPluginsThroughTheContract) {
    const std::shared_ptr<nodes::World> nodesWorld = getEngine().getService<nodes::NodesPlugin>().createWorld();
    world = graphics().getRenderWorld(*nodesWorld);
    const std::shared_ptr<nodes3d::NodeTree3D> tree = nodesWorld->getTree<nodes3d::NodeTree3D>();
    const nodes3d::Node3D bare = tree->add({});
    nodes3d::Node3D node = tree->add({});
    const std::shared_ptr<GuiPanel3D> panel = graphics().getGuiPanel(node.addComponent(graphics().getGuiPanelType(), {{"size", {1.0, 0.5}}}));
    const auto panels = getEngine().findClient<GuiPanels3DClient>();
    const auto guis = getEngine().findClient<ui::GuisClient>();

    const HaylenHandle surface = panels.getSurface(tree->getKey(), node.getKey(), 0);
    const HaylenHandle buttons = guis.mount(core::VariantJson::fromJson(core::Json::parse(kTwoButtons)), {.surface = surface});
    frames(4);
    const math::Vec2 one = guis.getBounds(buttons, "one").getCenter();
    const math::Vec3 toward = panels.getWorldPoint(tree->getKey(), node.getKey(), one) - camera.position;
    const GuiPanels3DClient::Hit met = panels.findPoint(tree->getKey(), node.getKey(), camera.position, toward);
    EXPECT_TRUE(met.hit);
    EXPECT_NEAR(met.point.x, one.x, 0.01F);
    EXPECT_FALSE(panels.findPoint(tree->getKey(), node.getKey(), camera.position, {0.0F, 1.0F, 0.0F}).hit);
    const std::optional<math::Vec2> shown = panel->getScreenPoint(one);
    ASSERT_TRUE(shown.has_value());
    click(*shown - getEngine().getService<graphics::Viewport>().getVisibleRect().getMin());
    EXPECT_EQ(findLastEvent("click").id, "one");
    EXPECT_THROW(static_cast<void>(panels.getSurface(tree->getKey(), bare.getKey(), 0)), core::ContractError);
}

// A session whose runtime composes layers shows the panel as a layer, whose instance stands in the world for the rays even before the panel drew there, and the panel is back in the world without the layer, under a runtime that composes none and once the session ended.
TEST_F(GuiPanel3DTest, ShowsAsALayerOfASessionThatComposesThem) {
    core::Engine& engine = getEngine();
    runtime.grant(xr::Session::Mode::ImmersiveVr);
    added = engine.getClient<xr::RuntimesClient>().add(runtime.getClient(), test::Owners::make(engine));
    std::shared_ptr<xr::Session> session;
    engine.getService<xr::Xr>().requestSession({.mode = xr::Session::Mode::ImmersiveVr}, {}, [&session](xr::Xr::Opening opening) { session = opening.session; });
    test::TestXrRuntime::Session* provided = runtime.getSession();
    ASSERT_NE(provided, nullptr);
    provided->report(xr::Session::State::Ready);
    provided->report(xr::Session::State::Focused);
    ASSERT_NE(session, nullptr);

    const std::shared_ptr<GuiPanel3D> panel = add({.size = {2.0F, 1.0F}});
    const std::shared_ptr<ui::Gui> gui = mountButtons(*panel);
    EXPECT_FALSE(panel->updateLayer(*session, camera));
    EXPECT_FALSE(panel->isLayer());

    runtime.composesLayers = true;
    EXPECT_TRUE(panel->updateLayer(*session, camera));
    EXPECT_TRUE(panel->isLayer());
    EXPECT_EQ(provided->getLayers().size(), 1U);
    frames(2);
    EXPECT_TRUE(panel->updateLayer(*session, camera));
    EXPECT_EQ(provided->getLayers().size(), 1U);
    EXPECT_EQ(world->size(), 1U);
    EXPECT_TRUE(world->point({.id = 7, .kind = Kind::Down, .device = ui::PointerEvent::Device::Pen}, getRay(*panel, *gui, "two"), {}));

    GuiPanel3D::Options curved = panel->getOptions();
    curved.curveRadius = 1.5F;
    panel->setOptions(curved);
    EXPECT_TRUE(panel->updateLayer(*session, camera));
    EXPECT_EQ(provided->getLayers().size(), 1U);

    const std::shared_ptr<GuiPanel3D> late = add({.size = {2.0F, 1.0F}, .transform = math::Mat4::compose({0.0F, 3.0F, -4.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})});
    EXPECT_TRUE(late->updateLayer(*session, camera));
    const std::shared_ptr<ui::Gui> lateGui = mountButtons(*late);
    EXPECT_EQ(world->size(), 2U);
    EXPECT_TRUE(world->point({.id = 8, .kind = Kind::Down, .device = ui::PointerEvent::Device::Pen}, getRay(*late, *lateGui, "two"), {}));
    late->removeLayer();

    curved.curveRadius = -1.5F;
    panel->setOptions(curved);
    EXPECT_THROW(static_cast<void>(panel->updateLayer(*session, camera)), std::invalid_argument);

    panel->removeLayer();
    EXPECT_FALSE(panel->isLayer());
    EXPECT_TRUE(provided->getLayers().empty());
    frames(2);
    EXPECT_EQ(engine.getError(), nullptr);
}

// The surface ends with the owner, which takes the GUIs along, and the panel then stays still.
TEST_F(GuiPanel3DTest, EndsItsSurfaceWithItsOwner) {
    core::LifetimeSource owner;
    const std::shared_ptr<GuiPanel3D> panel = graphics().createGuiPanel({}, owner.getLifetime());
    world->addPart(panel);
    const std::shared_ptr<ui::Gui> gui = mountButtons(*panel);
    owner.end();
    frames(3);
    EXPECT_TRUE(panel->getSurface()->isClosed());
    EXPECT_FALSE(getUi().isMounted(*gui));
    EXPECT_FALSE(world->point({.kind = Kind::Down}, getRay(*panel, *gui, "two"), {}));
    EXPECT_EQ(getEngine().getError(), nullptr);
}

TEST_F(GuiPanel3DTest, RefusesPanelsThatShowNothing) {
    EXPECT_THROW(static_cast<void>(add({.size = {0.0F, 1.0F}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(add({.unitsPerMeter = 0.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(add({.curveRadius = 0.1F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(add({.resolution = -1.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(add({.maxSide = ui::Surface::kMaxSide + 1})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(add({.renderOrder = Material3D::kMaxRenderOrder + 1})), std::invalid_argument);

    const std::shared_ptr<GuiPanel3D> panel = add({});
    GuiPanel3D::Options wrong = panel->getOptions();
    wrong.unitsPerMeter = std::numeric_limits<float>::infinity();
    EXPECT_THROW(panel->setOptions(wrong), std::invalid_argument);
    EXPECT_EQ(panel->getOptions().unitsPerMeter, 400.0F);
}

} // namespace haylen::graphics3d
