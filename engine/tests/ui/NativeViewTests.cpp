#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/2d/graphics/DrawList2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/gpu/Surface.hpp"
#include "haylen/graphics/BlendMode.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/input/MouseButton.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/NativeViewClient.hpp"
#include "haylen/platform/NativeViewsClient.hpp"
#include "haylen/platform/Output.hpp"
#include "haylen/platform/Outputs.hpp"
#include "haylen/platform/PlatformPlugin.hpp"
#include "haylen/platform/PluginStreams.hpp"
#include "haylen/platform/VideoStream.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/OverlayCollector.hpp"
#include "haylen/ui/Surface.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "haylen/ui/layers/Layer.hpp"
#include "haylen/ui/native/NativeView.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "haylen/ui/tools/GuiInspector.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "support/RecordingNativeViews.hpp"
#include "support/TestDevice.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class NativeViewTest : public ::testing::Test, public test::UiFixture {
  protected:
    static constexpr const char* kMap = R"({"kind": "nativeView", "id": "map", "plugin": "maps", "view": "map", "width": 200, "height": 100, "children": [{"kind": "label", "text": "Loading"}]})";

    NativeViewTest() : NativeViewTest(platform::NativeViewsClient::Stacking::Overlays) {}

    explicit NativeViewTest(platform::NativeViewsClient::Stacking stacking) : NativeViewTest(makeViews(stacking)) {}

    [[nodiscard]] test::RecordingNativeViews& getViews() const noexcept {
        return *views;
    }

    // Where a rectangle of the UI lands in framebuffer pixels of the window, where the platform places the views.
    [[nodiscard]] math::Rect2D toPixels(const math::Rect2D& rect) {
        const graphics::Viewport& viewport = getEngine().getService<graphics::Viewport>();
        const Backend& backend = getUi().getBackend();
        return math::Rect2D::fromMinMax(viewport.toFramebuffer(backend.toDesign(rect.getMin())), viewport.toFramebuffer(backend.toDesign(rect.getMax())));
    }

    [[nodiscard]] static std::optional<std::uint64_t> getViewId(const Gui& gui, std::string_view id) {
        return dynamic_cast<const NativeView&>(getComponent(gui, id)).getViewId();
    }

  private:
    explicit NativeViewTest(std::shared_ptr<test::RecordingNativeViews> made) : test::UiFixture(makeEngine(made)), views(std::move(made)) {
        views->addView("map");
    }

    [[nodiscard]] static std::shared_ptr<test::RecordingNativeViews> makeViews(platform::NativeViewsClient::Stacking stacking) {
        auto made = std::make_shared<test::RecordingNativeViews>();
        made->setStacking(stacking);
        return made;
    }

    [[nodiscard]] static std::unique_ptr<test::EngineFixture> makeEngine(const std::shared_ptr<test::RecordingNativeViews>& made) {
        test::EngineFixture::Options options;
        options.nativeViews = made;
        return std::make_unique<test::EngineFixture>(std::map<std::string, std::string>{}, nullptr, std::move(options));
    }

    std::shared_ptr<test::RecordingNativeViews> views;
};

TEST_F(NativeViewTest, PlacesTheViewWhereItsNodeLiesInEveryFrame) {
    auto gui = mount(std::string(R"({"kind": "column", "children": [)") + kMap + "]}");
    frames(2);
    const test::RecordingNativeViews::View& view = getViews().getLast();
    EXPECT_EQ(getViewId(*gui, "map"), view.getId());
    EXPECT_EQ(findLastEvent("ready").id, "map");

    const platform::NativeViewClient::Frame& frame = view.getFrame();
    EXPECT_TRUE(frame.visible);
    EXPECT_EQ(frame.rect, toPixels(getBounds(*gui, "map")));
    EXPECT_EQ(frame.linear, math::Vec4(1.0F, 0.0F, 0.0F, 1.0F));
    EXPECT_FLOAT_EQ(frame.opacity, 1.0F);
    EXPECT_TRUE(frame.touchRegions.empty());
    EXPECT_FALSE(frame.dragsHorizontally);
    EXPECT_FALSE(frame.dragsVertically);

    const std::size_t placed = view.getFrameCount();
    frames(3);
    EXPECT_EQ(view.getFrameCount(), placed + 3);
}

TEST_F(NativeViewTest, TellsTheViewTheAxesThatTheAreasAroundItDrag) {
    auto gui = mount(std::string(R"({"kind": "scroll", "align": "start", "width": 300, "height": 150, "children": [{"kind": "column", "children": [)") + kMap + R"(, {"kind": "label", "text": "Below", "height": 400}]}]})");
    frames(2);
    const platform::NativeViewClient::Frame& frame = getViews().getLast().getFrame();
    EXPECT_TRUE(frame.dragsVertically);
    EXPECT_FALSE(frame.dragsHorizontally);
}

// The views move in the window while the GPU draws what lies around them, so only a frame that moves, shows or hides a view presents with the window.
TEST_F(NativeViewTest, PresentsWithTheWindowTheFramesThatMoveAView) {
    auto gui = mount(std::string(R"({"kind": "scroll", "id": "page", "align": "start", "width": 300, "height": 150, "children": [{"kind": "column", "children": [)") + kMap + R"(, {"kind": "label", "text": "Below", "height": 400}]}]})");
    frames(2);
    const gpu::NullDevice& gpu = getFixture().device().getGpu();
    frames(kSettleFrames);
    EXPECT_FALSE(gpu.getLastFrame().withWindow);

    // The wheel turns beside the view, which would take the pointer over it, and scrolls the page at once where the pointer already rests over it.
    const math::Vec2 beside = getBounds(*gui, "page").getMin() + math::Vec2(250.0F, 120.0F);
    pointer(platform::Event::Type::MouseMove, beside);
    frames();
    wheel(beside, -1.0F);
    EXPECT_TRUE(gpu.getLastFrame().withWindow);
    frames(kSettleFrames);
    EXPECT_FALSE(gpu.getLastFrame().withWindow);

    gui->set("map", {{"visible", false}});
    frames();
    EXPECT_TRUE(gpu.getLastFrame().withWindow);
    frames();
    EXPECT_FALSE(gpu.getLastFrame().withWindow);
}

TEST(NativeViewPlaceholderTest, ShowsThePlaceholderWhereThePlatformHasNoViews) {
    test::UiFixture fixture;
    auto gui = fixture.mount(R"({"kind": "nativeView", "id": "map", "plugin": "maps", "view": "map", "width": 200, "height": 100, "children": [{"kind": "label", "text": "Loading"}]})");
    fixture.frames(2);
    EXPECT_EQ(fixture.findLastEvent("fail").value.at("message"), std::string(platform::NativeViewsClient::kAbsent));
    EXPECT_EQ(fixture.findLastEvent("fail").value.at("code"), "unsupported");
    EXPECT_EQ(test::UiFixture::findDrawnText(fixture.getUi(), "Loading").content, "Loading");
    EXPECT_FALSE(dynamic_cast<const NativeView&>(test::UiFixture::getComponent(*gui, "map")).getViewId().has_value());
}

TEST_F(NativeViewTest, ShowsThePlaceholderOfAViewThatFailsAndAsksAgainForAnotherView) {
    auto gui = mount(R"({"kind": "nativeView", "id": "map", "plugin": "maps", "view": "street", "width": 200, "height": 100, "children": [{"kind": "label", "text": "Loading"}]})");
    frames(2);
    EXPECT_EQ(findLastEvent("fail").value.at("message"), "The plugin added no view of this name.");
    EXPECT_EQ(findLastEvent("fail").value.at("code"), "notFound");
    EXPECT_EQ(findDrawnText(getUi(), "Loading").content, "Loading");
    EXPECT_TRUE(getViews().getLast().isReleased());
    EXPECT_EQ(getViews().getViews().size(), 1U);

    frames(3);
    EXPECT_EQ(getViews().getViews().size(), 1U);

    gui->set("map", {{"view", "map"}, {"params", {{"zoom", 12}}}});
    frames(2);
    ASSERT_EQ(getViews().getViews().size(), 2U);
    EXPECT_FALSE(getViews().getLast().isReleased());
    EXPECT_EQ(core::Json::parse(getViews().getLast().getParams()), core::Json({{"zoom", 12}}));

    gui->set("map", {{"params", {{"zoom", 14}}}});
    frames();
    EXPECT_EQ(core::Json::parse(getViews().getLast().getParams()), core::Json({{"zoom", 14}}));
    EXPECT_EQ(getViews().getViews().size(), 2U);
}

// A view at a rectangle of the screen is a GUI of its own that holds the view alone, whose layer puts it under the GUIs of higher layers.
TEST_F(NativeViewTest, PlacesAViewThatAGuiOfItsOwnHoldsAtARectangleOfTheScreen) {
    auto web = mount(R"({"kind": "stack", "children": [{"kind": "nativeView", "id": "map", "plugin": "maps", "view": "map", "position": "absolute", "inset": {"left": 30, "top": 40}, "width": 200, "height": 100}]})");
    auto bar = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "bar", "text": "Back", "width": 400, "height": 60}]})", Placement::Screen, 1);
    frames(2);
    EXPECT_EQ(getBounds(*web, "map"), math::Rect2D(30.0F, 40.0F, 200.0F, 100.0F));

    const test::RecordingNativeViews::View& view = getViews().getLast();
    EXPECT_EQ(view.getFrame().rect, toPixels(math::Rect2D(30.0F, 40.0F, 200.0F, 100.0F)));
    ASSERT_EQ(view.getTouchRegions().size(), 1U);
    const HaylenRect& region = view.getTouchRegions().front();
    EXPECT_EQ(math::Rect2D(region.x, region.y, region.width, region.height), toPixels(getBounds(*bar, "bar").intersection(getBounds(*web, "map"))));
}

TEST_F(NativeViewTest, LeavesThePartsThatContentCoversToTheGuiUnlessTheViewIsExclusive) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "column", "width": 300, "height": 200, "children": [
        {"kind": "nativeView", "id": "map", "plugin": "maps", "view": "map", "width": 300, "height": 200},
        {"kind": "button", "id": "menu", "text": "Menu", "position": "absolute", "inset": {"top": 0, "start": 0}, "width": 100, "height": 40, "zIndex": 1}
    ]}]})");
    // clang-format on
    frames(2);
    const test::RecordingNativeViews::View& view = getViews().getLast();
    ASSERT_EQ(view.getTouchRegions().size(), 1U);
    const math::Rect2D covered = toPixels(getBounds(*gui, "menu").intersection(getBounds(*gui, "map")));
    const HaylenRect& region = view.getTouchRegions().front();
    EXPECT_EQ(math::Rect2D(region.x, region.y, region.width, region.height), covered);

    gui->set("map", {{"exclusive", true}});
    frames(2);
    EXPECT_TRUE(view.getTouchRegions().empty());
}

TEST_F(NativeViewTest, LeavesTheMenuOfAButtonThatDrewBeforeTheViewToTheGui) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "gap": 0, "align": "start", "children": [
        {"kind": "menuButton", "id": "file", "text": "File", "items": [{"id": "new", "text": "New"}, {"id": "open", "text": "Open"}]},
        {"kind": "nativeView", "id": "map", "plugin": "maps", "view": "map", "width": 600, "height": 400}
    ]})");
    // clang-format on
    frames(2);
    const test::RecordingNativeViews::View& view = getViews().getLast();
    EXPECT_TRUE(view.getTouchRegions().empty());

    click(*gui, "file");
    frames(kSettleFrames);
    ASSERT_EQ(view.getTouchRegions().size(), 1U);
    const HaylenRect& region = view.getTouchRegions().front();
    ASSERT_EQ(getUi().getFocus().getOverlays().getEntries().size(), 1U);
    const math::Rect2D menu = getUi().getFocus().getOverlays().getEntries().front().frame;
    EXPECT_EQ(math::Rect2D(region.x, region.y, region.width, region.height), toPixels(menu.intersection(getBounds(*gui, "map"))));
    ASSERT_EQ(getViews().getOverlays().size(), 1U);
    EXPECT_TRUE(getViews().getOverlays().front()->getFrame().visible);
}

// What the UI shows over the GUIs without a node of its own shows over a view too, where the platform stacks its views with overlays. A tooltip and a row that the mouse drags leave the clicks to the view, while a message keeps those that land on it.
TEST_F(NativeViewTest, ShowsATooltipADraggedRowAndAMessageOverAView) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "gap": 0, "children": [
        {"kind": "button", "id": "save", "text": "Save", "tooltip": "Saves the place", "width": 200, "height": 40},
        {"kind": "list", "id": "places", "width": 200, "draggable": true, "items": [{"id": "harbor", "text": "Harbor"}]},
        {"kind": "nativeView", "id": "map", "plugin": "maps", "view": "map", "grow": 1}
    ]})");
    // clang-format on
    frames(2);
    const test::RecordingNativeViews::View& view = getViews().getLast();
    const math::Rect2D map = getBounds(*gui, "map");
    const auto isOverlaid = [this] { return !getViews().getOverlays().empty() && getViews().getOverlays().front()->getFrame().visible; };
    EXPECT_FALSE(isOverlaid());

    const math::Rect2D places = getBounds(*gui, "places");
    pointer(platform::Event::Type::MouseMove, {places.getCenter().x, places.y + getMetric(Theme::Metric::ListRowHeight) * 0.5F});
    frames();
    pointer(platform::Event::Type::MouseDown, {places.getCenter().x, places.y + getMetric(Theme::Metric::ListRowHeight) * 0.5F});
    frames(2);
    pointer(platform::Event::Type::MouseMove, map.getCenter());
    frames(2);
    EXPECT_TRUE(isOverlaid()) << "The dragged row shows over the view.";
    EXPECT_TRUE(view.getTouchRegions().empty());
    pointer(platform::Event::Type::MouseUp, map.getCenter());
    pointer(platform::Event::Type::MouseMove, {map.getCenter().x, map.getBottom() - 1.0F});
    frames(kSettleFrames);
    EXPECT_FALSE(isOverlaid());

    gui->set("places", {{"visible", false}});
    frames(2);
    pointer(platform::Event::Type::MouseMove, getBounds(*gui, "save").getCenter());
    frames(static_cast<int>(getMetric(Theme::Metric::TooltipDelay) * 60.0F) + 5);
    EXPECT_TRUE(isOverlaid()) << "The tooltip of the button shows over the view.";
    EXPECT_TRUE(view.getTouchRegions().empty());
    pointer(platform::Event::Type::MouseMove, getBounds(*gui, "map").getCenter());
    frames(kSettleFrames);
    EXPECT_FALSE(isOverlaid());

    static_cast<void>(getUi().getNavigation().showMessage({{"text", "Saved"}, {"duration", 0}}));
    frames(kSettleFrames);
    EXPECT_TRUE(isOverlaid()) << "The message shows over the view.";
    EXPECT_EQ(view.getTouchRegions().size(), 1U);
}

TEST_F(NativeViewTest, LeavesTheEditMenuOfAFieldToTheGui) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "gap": 0, "align": "start", "children": [
        {"kind": "textField", "id": "place", "value": "Harbor", "width": 300},
        {"kind": "nativeView", "id": "map", "plugin": "maps", "view": "map", "width": 600, "height": 400}
    ]})");
    // clang-format on
    frames(2);
    const math::Rect2D place = getBounds(*gui, "place");
    const math::Vec2 point{place.x + 40.0F, place.getBottom() - 4.0F};
    pointer(platform::Event::Type::MouseMove, point);
    frames();
    pointer(platform::Event::Type::MouseDown, point, input::MouseButton::Right);
    frames();
    pointer(platform::Event::Type::MouseUp, point, input::MouseButton::Right);
    frames(3);
    EXPECT_EQ(getViews().getLast().getTouchRegions().size(), 1U);
    ASSERT_EQ(getViews().getOverlays().size(), 1U);
    EXPECT_TRUE(getViews().getOverlays().front()->getFrame().visible);
}

TEST_F(NativeViewTest, DrawsTheContentOverAViewIntoAnOverlayRightOverItWhileContentCoversIt) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "column", "width": 300, "height": 200, "children": [
        {"kind": "nativeView", "id": "map", "plugin": "maps", "view": "map", "width": 300, "height": 200},
        {"kind": "button", "id": "menu", "text": "Menu", "position": "absolute", "inset": {"top": 0, "start": 0}, "width": 100, "height": 40, "zIndex": 1}
    ]}, {"kind": "nativeView", "id": "street", "plugin": "maps", "view": "map", "width": 300, "height": 100}]})");
    // clang-format on
    frames(2);
    ASSERT_EQ(getViews().getViews().size(), 2U);
    const test::RecordingNativeViews::View& map = *getViews().getViews()[0];
    const test::RecordingNativeViews::View& street = *getViews().getViews()[1];
    EXPECT_EQ(map.getFrame().layer, 0U);
    EXPECT_EQ(street.getFrame().layer, 1U);

    ASSERT_EQ(getViews().getOverlays().size(), 1U);
    const test::RecordingNativeViews::Overlay& overlay = *getViews().getOverlays().front();
    const math::Rect2D shown = map.getFrame().rect.intersection(map.getFrame().clip);
    const math::Vec2 low{std::floor(shown.x), std::floor(shown.y)};
    const math::Vec2 high{std::ceil(shown.getRight()), std::ceil(shown.getBottom())};
    EXPECT_TRUE(overlay.getFrame().visible);
    EXPECT_EQ(overlay.getFrame().layer, 0U);
    EXPECT_EQ(overlay.getFrame().rect, math::Rect2D::fromMinMax(low, high));

    gui->set("menu", {{"visible", false}});
    frames(2);
    EXPECT_FALSE(overlay.getFrame().visible);
    EXPECT_TRUE(map.getTouchRegions().empty());
    EXPECT_EQ(getViews().getOverlays().size(), 1U);

    gui->set("menu", {{"visible", true}});
    frames(2);
    EXPECT_TRUE(overlay.getFrame().visible);
    EXPECT_EQ(getViews().getOverlays().size(), 1U);

    getUi().unmount(*gui);
    frames();
    EXPECT_FALSE(overlay.getFrame().visible);
}

// A layer of a plugin over the GUIs that paints a badge.
class NativeViewLayerTest : public NativeViewTest {
  protected:
    class Badge final : public Layer {
      public:
        explicit Badge(const math::Rect2D& badgeArea) noexcept : area(badgeArea) {}

        [[nodiscard]] int getOrder() const noexcept override {
            return 1;
        }

        void draw(const DrawContext& context) override {
            Painter painter(context.list);
            painter.drawShape({.bounds = area, .color = math::Color::white()});
        }

      private:
        math::Rect2D area;
    };

    core::LifetimeSource owner;
};

TEST_F(NativeViewLayerTest, DrawsALayerOfAPluginOverAViewIntoTheOverlayOfTheView) {
    auto gui = mount(std::string(R"({"kind": "column", "children": [)") + kMap + "]}");
    frames(2);
    const test::RecordingNativeViews::View& view = getViews().getLast();
    EXPECT_TRUE(getViews().getOverlays().empty());

    const math::Rect2D map = getBounds(*gui, "map");
    const math::Rect2D badge{map.x + 10.0F, map.y + 10.0F, 40.0F, 20.0F};
    getUi().addLayer(std::make_shared<Badge>(badge), owner.getLifetime());
    frames(2);
    ASSERT_EQ(getViews().getOverlays().size(), 1U);
    EXPECT_TRUE(getViews().getOverlays().front()->getFrame().visible);
    ASSERT_EQ(view.getTouchRegions().size(), 1U);
    const HaylenRect& region = view.getTouchRegions().front();
    EXPECT_EQ(math::Rect2D(region.x, region.y, region.width, region.height), toPixels(badge));

    owner.end();
    frames(2);
    EXPECT_FALSE(getViews().getOverlays().front()->getFrame().visible);
    EXPECT_TRUE(view.getTouchRegions().empty());
}

class NativeViewAboveTest : public NativeViewTest {
  protected:
    NativeViewAboveTest() : NativeViewTest(platform::NativeViewsClient::Stacking::Above) {}
};

TEST_F(NativeViewAboveTest, LeavesEveryPointerToAViewThatThePlatformStacksOverTheGui) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "width": 300, "height": 200, "children": [
        {"kind": "nativeView", "id": "map", "plugin": "maps", "view": "map", "width": 300, "height": 200},
        {"kind": "button", "id": "menu", "text": "Menu", "position": "absolute", "inset": {"top": 0, "start": 0}, "width": 100, "height": 40, "zIndex": 1}
    ]})");
    // clang-format on
    frames(2);
    EXPECT_TRUE(getViews().getLast().getFrame().visible);
    EXPECT_TRUE(getViews().getLast().getTouchRegions().empty());
    EXPECT_TRUE(getViews().getOverlays().empty());
}

class NativeViewCutoutsTest : public NativeViewTest {
  protected:
    NativeViewCutoutsTest() : NativeViewTest(platform::NativeViewsClient::Stacking::Cutouts) {}

    [[nodiscard]] static std::size_t countErasedShapes(const Gui& gui, std::string_view id) {
        std::size_t count = 0;
        for (const graphics2d::DrawList2D::Command& command : getComponent(gui, id).getPaint().getDraws().getCommands()) {
            const auto* shape = std::get_if<graphics2d::DrawList2D::Shape>(&command);
            if (shape != nullptr && shape->blend == graphics::BlendMode::Type::Erase) {
                ++count;
            }
        }

        return count;
    }
};

TEST_F(NativeViewCutoutsTest, ErasesTheShapeOfAViewUnderTheCanvasAndLeavesTheContentOverItToTheGui) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "column", "width": 300, "height": 200, "children": [
        {"kind": "nativeView", "id": "map", "plugin": "maps", "view": "map", "width": 300, "height": 200},
        {"kind": "button", "id": "menu", "text": "Menu", "position": "absolute", "inset": {"top": 0, "start": 0}, "width": 100, "height": 40, "zIndex": 1}
    ]}]})");
    // clang-format on
    frames(2);
    EXPECT_EQ(countErasedShapes(*gui, "map"), 1U);
    EXPECT_EQ(getViews().getLast().getTouchRegions().size(), 1U);
    EXPECT_TRUE(getViews().getOverlays().empty());
}

TEST_F(NativeViewTest, KeepsItsViewThroughARebuildAndHidesAndReleasesIt) {
    auto gui = mount(std::string(R"({"kind": "column", "id": "page", "children": [)") + kMap + "]}");
    frames(2);
    const test::RecordingNativeViews::View& view = getViews().getLast();

    gui->replaceChildren("page", core::Json::array({core::Json::parse(kMap)}));
    frames(2);
    EXPECT_EQ(getViews().getViews().size(), 1U);
    EXPECT_FALSE(view.isReleased());
    EXPECT_EQ(getViewId(*gui, "map"), view.getId());

    gui->set("map", {{"visible", false}});
    frames(2);
    EXPECT_FALSE(view.getFrame().visible);

    gui->set("map", {{"visible", true}});
    frames(2);
    EXPECT_TRUE(view.getFrame().visible);

    getUi().unmount(*gui);
    frames();
    EXPECT_TRUE(view.isReleased());
}

// A view that takes no parameters once it is made fails when they change, so a GUI that builds its node again with the same ones hands it none.
TEST_F(NativeViewTest, HandsAViewItsParametersOnlyOnceTheyDiffer) {
    const core::Json map = {{"kind", "nativeView"}, {"id", "map"}, {"plugin", "maps"}, {"view", "map"}, {"params", {{"zoom", 12}}}};
    auto gui = mount(R"({"kind": "column", "id": "page"})");
    gui->replaceChildren("page", core::Json::array({map}));
    frames(2);
    const test::RecordingNativeViews::View& view = getViews().getLast();

    gui->replaceChildren("page", core::Json::array({map}));
    gui->set("map", {{"params", {{"zoom", 12}}}});
    frames(2);
    EXPECT_EQ(view.getParamChanges(), 0U);

    core::Json plain = map;
    plain.erase("params");
    gui->replaceChildren("page", core::Json::array({plain}));
    frames(2);
    EXPECT_EQ(view.getParams(), "{}");
    EXPECT_EQ(view.getParamChanges(), 1U);
    EXPECT_EQ(getViews().getViews().size(), 1U);
}

// The inspector lists the view of a native view with its plugin, its mode and its state, where the last frame placed it and the bands that the content of the GUI over it covers, which the console command "guiTree" prints.
TEST_F(NativeViewTest, DescribesItsViewToTheInspector) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "column", "width": 300, "height": 200, "children": [
        {"kind": "nativeView", "id": "map", "plugin": "maps", "view": "map", "width": 300, "height": 200},
        {"kind": "button", "id": "menu", "text": "Menu", "position": "absolute", "inset": {"top": 0, "start": 0}, "width": 100, "height": 40, "zIndex": 1}
    ]}]})");
    // clang-format on
    frames(2);
    const test::RecordingNativeViews::View& view = getViews().getLast();

    std::vector<GuiInspector::Node> nodes;
    getUi().getContext().getInspector().collectNodes(getUi().getContext(), *gui, nodes);
    const auto found = std::ranges::find(nodes, std::string_view("map"), &GuiInspector::Node::id);
    ASSERT_NE(found, nodes.end());
    const core::Json& details = found->details;
    EXPECT_EQ(details.value("state", ""), "shown");
    EXPECT_EQ(details.value("mode", ""), "layered");
    EXPECT_EQ(details.value("number", std::uint64_t{0}), view.getId());

    const math::Rect2D frame = view.getFrame().rect;
    ASSERT_TRUE(details.contains("frame"));
    EXPECT_EQ(details["frame"].value("width", 0.0F), frame.width);
    EXPECT_EQ(details["frame"].value("height", 0.0F), frame.height);
    EXPECT_EQ(details.value("layer", 1U), 0U);

    const math::Rect2D covered = toPixels(getBounds(*gui, "menu").intersection(getBounds(*gui, "map")));
    ASSERT_EQ(details["touchRegions"].size(), 1U);
    EXPECT_EQ(details["touchRegions"][0].value("width", 0.0F), covered.width);
    ASSERT_TRUE(details.contains("overlay"));
    EXPECT_EQ(details["overlay"].value("width", 0.0F), frame.intersection(view.getFrame().clip).width);

    gui->set("menu", {{"visible", false}});
    frames(2);
    nodes.clear();
    getUi().getContext().getInspector().collectNodes(getUi().getContext(), *gui, nodes);
    const auto uncovered = std::ranges::find(nodes, std::string_view("map"), &GuiInspector::Node::id);
    ASSERT_NE(uncovered, nodes.end());
    EXPECT_TRUE(uncovered->details["touchRegions"].empty());
    EXPECT_FALSE(uncovered->details.contains("overlay"));
}

// A view that takes the focus is a control of the focus of its GUI: Tab enters it at its first control and Shift and Tab at its last one, the Tab that leaves its controls goes on from its node, and the focus that the GUI moves off the node takes the keyboard back from a view that holds it.
TEST_F(NativeViewTest, TabsThroughAFocusableViewInTheOrderOfItsGui) {
    using Kind = platform::NativeViewsClient::EventKind;
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "button", "id": "before", "text": "Before", "autofocus": true},
        {"kind": "nativeView", "id": "map", "plugin": "maps", "view": "map", "focusable": true, "width": 200, "height": 100, "children": [{"kind": "label", "text": "Loading"}]},
        {"kind": "button", "id": "after", "text": "After"}
    ]})");
    // clang-format on
    frames(2);
    ASSERT_TRUE(isFocused(*gui, "before"));
    test::RecordingNativeViews::View& view = getViews().getLast();

    key(input::Key::Tab);
    EXPECT_TRUE(isFocused(*gui, "map"));
    view.report({.kind = Kind::Focused});
    frames();
    view.report({.kind = Kind::FocusNext});
    frames(2);
    EXPECT_TRUE(isFocused(*gui, "after"));
    EXPECT_EQ(view.getFocusMoves(), (std::vector<std::string>{"first"}));

    for (const platform::Event::Type type : {platform::Event::Type::KeyDown, platform::Event::Type::KeyUp}) {
        getEngine().handleEvent({.type = type, .key = input::Key::Tab, .modifiers = {.shift = true}});
        frames();
    }

    EXPECT_TRUE(isFocused(*gui, "map"));
    view.report({.kind = Kind::FocusPrevious});
    frames(2);
    EXPECT_TRUE(isFocused(*gui, "before"));

    key(input::Key::Tab);
    key(input::Key::Tab);
    EXPECT_TRUE(isFocused(*gui, "after"));
    EXPECT_EQ(view.getFocusMoves(), (std::vector<std::string>{"first", "last", "first", "blur"}));
}

// A finger outside a view takes the keyboard from it on Android while the focus of the GUI stays on its node without its ring, and the first arrow shows the focus where it is, so the view takes the keyboard again, once.
TEST_F(NativeViewTest, GivesAViewTheKeyboardAgainWithTheFirstArrowAfterAFinger) {
    using Kind = platform::NativeViewsClient::EventKind;
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "button", "id": "before", "text": "Before", "autofocus": true},
        {"kind": "nativeView", "id": "map", "plugin": "maps", "view": "map", "focusable": true, "width": 200, "height": 100},
        {"kind": "label", "id": "title", "text": "Title"}
    ]})");
    // clang-format on
    frames(2);
    test::RecordingNativeViews::View& view = getViews().getLast();
    key(input::Key::Tab);
    view.report({.kind = Kind::Focused});
    frames();

    const math::Vec2 outside = getComponent(*gui, "title").getBounds().getCenter();
    touch(platform::Event::Type::TouchBegan, 1, outside);
    view.report({.kind = Kind::Blurred});
    frames();
    touch(platform::Event::Type::TouchEnded, 1, outside);
    frames(2);
    ASSERT_TRUE(isFocused(*gui, "map"));
    EXPECT_EQ(view.getFocusMoves(), (std::vector<std::string>{"first"}));

    key(input::Key::Down);
    EXPECT_TRUE(isFocused(*gui, "map"));
    EXPECT_EQ(view.getFocusMoves(), (std::vector<std::string>{"first", "first"}));
}

// A screen reader reaches the elements of a view that the platform shows itself inside the element of its node, between the elements of the nodes around it.
TEST_F(NativeViewTest, IsAnElementThatHoldsItsViewAmongTheElementsOfItsGui) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "button", "text": "Before"},
        {"kind": "nativeView", "id": "map", "plugin": "maps", "view": "map", "width": 200, "height": 100, "children": [{"kind": "label", "text": "Loading"}]},
        {"kind": "button", "text": "After"}
    ]})");
    // clang-format on
    getEngine().getAccessibility().setTreeEnabled(true);
    frames(2);
    const std::optional<std::uint64_t> viewId = getViewId(*gui, "map");
    ASSERT_TRUE(viewId.has_value());

    std::vector<std::string> order;
    for (const platform::AccessibilityElement& element : getEngine().getAccessibility().getElements()) {
        if (element.nativeView == *viewId) {
            EXPECT_EQ(element.role, platform::AccessibilityElement::Role::Group);
            order.emplace_back("map");
        } else if (element.role == platform::AccessibilityElement::Role::Button) {
            order.push_back(element.label);
        }
    }

    EXPECT_EQ(order, (std::vector<std::string>{"Before", "map", "After"}));
}

TEST_F(NativeViewTest, FitsTheSizeThatTheContentOfTheViewPrefers) {
    auto gui = mount(R"({"kind": "column", "alignItems": "start", "children": [{"kind": "nativeView", "id": "map", "plugin": "maps", "view": "map", "fit": "content"}]})");
    frames(2);
    const math::Vec2 pixelsPerUnit = toPixels({0.0F, 0.0F, 1.0F, 1.0F}).getSize();
    getViews().getLast().report({.kind = platform::NativeViewsClient::EventKind::PreferredSize, .size = {300.0F * pixelsPerUnit.x, 120.0F * pixelsPerUnit.y}});
    frames(3);
    const math::Vec2 size = getBounds(*gui, "map").getSize();
    EXPECT_NEAR(size.x, 300.0F, 0.01F);
    EXPECT_NEAR(size.y, 120.0F, 0.01F);
}

TEST_F(NativeViewTest, DrawsThePictureOfAStreamViewAndHandsItTheInputOfItsNode) {
    getViews().addView("camera");
    const std::shared_ptr<platform::VideoStream> stream = getEngine().getService<platform::PlatformPlugin>().getStreams().openVideo("maps", "camera", platform::VideoStream::Format::Rgba8, 0, 0);
    const std::vector<std::byte> pixels(4U * 4U * 4U, std::byte{255});
    stream->push(pixels.data(), 4, 4, 16, 0.0);
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "nativeView", "id": "camera", "plugin": "maps", "view": "camera", "mode": "stream", "focusable": true, "width": 200, "height": 100, "style": {"radius": 12}, "children": [{"kind": "label", "text": "Loading"}]}]})");
    frames(3);
    const test::RecordingNativeViews::View& view = getViews().getLast();
    EXPECT_EQ(view.getMode(), platform::NativeViewsClient::Mode::Stream);
    EXPECT_EQ(findLastEvent("ready").id, "camera");
    EXPECT_TRUE(view.getFrame().visible);
    EXPECT_TRUE(view.getTouchRegions().empty());

    const math::Rect2D bounds = getBounds(*gui, "camera");
    const auto drawn = inspect(getUi());
    const auto picture = std::ranges::find_if(drawn.shapes, [&](const graphics2d::Shape2D& shape) { return shape.texture.isValid() && shape.bounds == bounds; });
    ASSERT_NE(picture, drawn.shapes.end());
    EXPECT_FLOAT_EQ(picture->radii[0], 12.0F);
    EXPECT_FLOAT_EQ(view.getFrame().radii.x, 12.0F * toPixels({0.0F, 0.0F, 1.0F, 1.0F}).width);

    // The mouse enters the picture before it presses it.
    click(*gui, "camera");
    const auto pressed = std::ranges::find(view.getPointers(), platform::PointerPhase::Down, &platform::NativeViewClient::Pointer::phase);
    ASSERT_NE(pressed, view.getPointers().end());
    const platform::NativeViewClient::Pointer& down = *pressed;
    const math::Vec2 middle = toPixels(bounds).getSize() * 0.5F;
    EXPECT_NEAR(down.position.x, middle.x, 1.0F);
    EXPECT_NEAR(down.position.y, middle.y, 1.0F);
    EXPECT_EQ(view.getPointers().back().phase, platform::PointerPhase::Up);

    gui->command(getUi().getContext(), "camera", "focus", core::Json::object());
    frames();
    key(input::Key::A);
    type(U"\u00e9");
    key(input::Key::Tab);
    EXPECT_EQ(view.getKeys(), (std::vector<std::string>{"a", "-a"}));
    EXPECT_EQ(view.getText(), "\u00e9");
}

TEST_F(NativeViewTest, FailsAStreamViewWhosePluginOpenedNoStream) {
    getViews().addView("screen");
    mount(R"({"kind": "nativeView", "id": "screen", "plugin": "maps", "view": "screen", "mode": "texture", "width": 200, "height": 100, "children": [{"kind": "label", "text": "Loading"}]})");
    frames(2);
    EXPECT_NE(findLastEvent("fail").value.at("message").get<std::string>().find("which it has not opened"), std::string::npos);
    EXPECT_EQ(findDrawnText(getUi(), "Loading").content, "Loading");
    EXPECT_TRUE(getViews().getLast().isReleased());
}

TEST_F(NativeViewTest, ScrollsAListOfViewsWithoutAllocating) {
    // The engine allocates a little every frame on its own, so the frames of a list of views must allocate exactly what the frames of a list of labels allocate, once each list scrolled to its end and back.
    // clang-format off
    const auto measure = [this](const std::string& item) {
        std::string items;
        for (int index = 0; index < 12; ++index) {
            items += (index == 0 ? "" : ",") + item;
        }

        auto gui = mount(R"({"kind": "scroll", "id": "area", "align": "start", "width": 400, "height": 300, "children": [{"kind": "column", "gap": 0, "children": [)" + items + "]}]}");
        frames(10);
        const auto scroll = [this] {
            for (int frame = 0; frame < 30; ++frame) {
                wheel({200.0F, 150.0F}, frame < 15 ? -1.0F : 1.0F);
            }
        };
        scroll();

        const test::AllocationTracker tracker;
        scroll();
        const std::size_t total = tracker.getTotal();
        getUi().unmount(*gui);
        frames();
        return total;
    };
    // clang-format on
    const std::size_t labels = measure(R"({"kind": "label", "text": "Row", "height": 80})");
    EXPECT_EQ(measure(R"({"kind": "nativeView", "plugin": "maps", "view": "map", "height": 80})"), labels);
}

// A GUI on an output shows its views in the window of the output, in the pixels of its target, with the content over a view in an overlay of that window.
TEST_F(NativeViewTest, ShowsTheViewsOfAGuiOnAnOutputInTheWindowOfTheOutput) {
    getFixture().device().setDisplays({
        {.id = "main-id", .name = "main", .bounds = {0.0F, 0.0F, 1920.0F, 1080.0F}, .workArea = {0.0F, 0.0F, 1920.0F, 1080.0F}, .pixelDensity = 1.0F, .refreshRate = 60.0F, .primary = true},
        {.id = "side-id", .name = "side", .bounds = {1920.0F, 0.0F, 1600.0F, 900.0F}, .workArea = {1920.0F, 0.0F, 1600.0F, 900.0F}, .pixelDensity = 2.0F, .refreshRate = 60.0F},
    });
    getEngine().handleEvent({.type = platform::Event::Type::DisplaysChanged});
    const std::shared_ptr<platform::Output> output = getEngine().getOutputs().open("side-id", {.fullscreen = false, .size = {800.0F, 450.0F}});
    getFixture().device().setOutputReport(output->getId(), {.surface = gpu::Surface{.size = {.width = 1600, .height = 900, .windowWidth = 1600, .windowHeight = 900}}, .pixelDensity = 2.0F});
    getEngine().handleEvent({.type = platform::Event::Type::OutputChanged, .output = output->getId()});
    frames();
    ASSERT_EQ(output->getState(), platform::Output::State::Shown);

    const std::shared_ptr<Gui> screen = mount(std::string(R"({"kind": "column", "children": [)") + kMap + "]}");
    const std::shared_ptr<Surface> surface = getUi().createSurface(output);
    const std::shared_ptr<Gui> gui = getUi().createGui(core::Json::parse(std::string(R"({"kind": "stack", "children": [)") + kMap + R"(, {"kind": "label", "text": "Over the map"}]})"));
    getUi().mount(gui, {.surface = surface.get()});
    frames(2);

    const test::RecordingNativeViews::View& view = getViews().getLast();
    EXPECT_EQ(view.getOutput(), output->getId());
    EXPECT_NE(getViewId(*gui, "map"), getViewId(*screen, "map"));
    const math::Rect2D bounds = getBounds(*gui, "map");
    EXPECT_EQ(view.getFrame().rect, (math::Rect2D{bounds.x * 2.0F, bounds.y * 2.0F, bounds.width * 2.0F, bounds.height * 2.0F}));
    const auto overlay = std::ranges::find_if(getViews().getOverlays(), [&](const auto& opened) { return opened->getOutput() == output->getId(); });
    ASSERT_NE(overlay, getViews().getOverlays().end());
    EXPECT_TRUE((*overlay)->getFrame().visible);

    // The view hides once its GUI leaves the surface of the closed output.
    getEngine().getOutputs().close(*output);
    frames(2);
    EXPECT_FALSE(view.getFrame().visible);
}

// A render target lies in no window, so its GUIs show a view as the picture of its stream, and a view of the `layered` mode fails with the sentence that says so.
TEST_F(NativeViewTest, ShowsTheViewsOfAGuiInARenderTargetOnlyAsPictures) {
    getViews().addView("camera");
    const std::shared_ptr<platform::VideoStream> stream = getEngine().getService<platform::PlatformPlugin>().getStreams().openVideo("maps", "camera", platform::VideoStream::Format::Rgba8, 0, 0);
    const std::vector<std::byte> pixels(4U * 4U * 4U, std::byte{255});
    stream->push(pixels.data(), 4, 4, 16, 0.0);
    const std::shared_ptr<Surface> surface = getUi().createSurface({.width = 400, .height = 400, .pixelDensity = 2.0F});
    const std::shared_ptr<Gui> gui = getUi().createGui(core::Json::parse(std::string(R"({"kind": "column", "children": [)") + kMap + R"(, {"kind": "nativeView", "id": "camera", "plugin": "maps", "view": "camera", "mode": "stream", "width": 100, "height": 50, "children": [{"kind": "label", "text": "Starting"}]}]})"));
    getUi().mount(gui, {.surface = surface.get()});
    frames(3);

    EXPECT_NE(findLastEvent("fail").value.at("message").get<std::string>().find("shows a native view only as a picture"), std::string::npos);
    EXPECT_FALSE(getViewId(*gui, "map").has_value());
    const test::RecordingNativeViews::View& view = getViews().getLast();
    EXPECT_EQ(view.getView(), "camera");
    EXPECT_EQ(view.getOutput(), 0U);
    EXPECT_EQ(findLastEvent("ready").id, "camera");
    const math::Rect2D bounds = getBounds(*gui, "camera");
    EXPECT_EQ(view.getFrame().rect, (math::Rect2D{bounds.x * 2.0F, bounds.y * 2.0F, bounds.width * 2.0F, bounds.height * 2.0F}));

    for (const PointerEvent::Kind kind : {PointerEvent::Kind::Down, PointerEvent::Kind::Up}) {
        surface->pointer({.kind = kind, .position = bounds.getCenter()});
        frames();
    }

    ASSERT_FALSE(view.getPointers().empty());
    EXPECT_EQ(view.getPointers().front().phase, platform::PointerPhase::Down);
    EXPECT_NEAR(view.getPointers().front().position.x, bounds.width, 1.0F);
    EXPECT_NEAR(view.getPointers().front().position.y, bounds.height, 1.0F);
}

} // namespace haylen::ui
