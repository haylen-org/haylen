#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/SystemInfo.hpp"
#include "haylen/platform/Theme.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Invalidation.hpp"
#include "haylen/ui/style/ComponentStyle.hpp"
#include "haylen/ui/style/StyleKey.hpp"
#include "support/AllocationTracker.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class ComponentStyleTest : public ::testing::Test, public test::UiFixture {
  protected:
    static constexpr math::Color kTheme = math::Color::fromRgba8(200, 0, 0);
    static constexpr math::Color kClass = math::Color::fromRgba8(0, 0, 200);
    static constexpr math::Color kOwn = math::Color::fromRgba8(0, 200, 0);
    static constexpr math::Color kOther = math::Color::fromRgba8(200, 200, 0);

    [[nodiscard]] static std::uint32_t getBackground(const Gui& gui, std::string_view id) {
        return getComponent(gui, id).getStyle().getNode().box.background.color.toRgba8();
    }

    [[nodiscard]] static ComponentStyle read(const std::string& json) {
        return ComponentStyle::fromJson(core::Json::parse(json), "button.style");
    }

    void hover(const Gui& gui, std::string_view id) {
        pointer(platform::Event::Type::MouseMove, getBounds(gui, id).getCenter());
        frames(2);
    }

    void leave() {
        pointer(platform::Event::Type::MouseMove, {4.0F, 4.0F});
        frames(2);
    }

    // Adds and shows a theme whose buttons turn red under the pointer and whose class `quiet` paints a node blue.
    void useStyledTheme() {
        // clang-format off
        getUi().addTheme(getEngine(), core::JsonReader(core::Json::parse(R"({
            "name": "styled",
            "components": {"button": {"hovered": {"background": "#FFC80000"}}},
            "classes": {"quiet": {"background": "#FF0000C8"}}
        })"), "theme.json"));
        // clang-format on
        getUi().setTheme("styled");
    }

    // Adds and shows a theme whose class `roomy` sets the height of the controls and the color role `accent`, and whose cards make their controls 70 units high.
    void useRoles(int controlHeight, const std::string& accent) {
        const core::Json card = {{"metrics", {{"controlHeight", 70}}}};
        const core::Json roomy = {{"metrics", {{"controlHeight", controlHeight}}}, {"colors", {{"accent", accent}}}};
        getUi().addTheme(getEngine(), core::JsonReader({{"name", "roles"}, {"components", {{"card", card}}}, {"classes", {{"roomy", roomy}}}}, "theme.json"));
        getUi().setTheme("roles");
    }

    // Runs frames and returns what they allocated.
    [[nodiscard]] std::size_t trackFrames(int count) {
        const test::AllocationTracker tracker;
        frames(count);
        return tracker.getTotal();
    }
};

// The layers apply from the defaults of the kind up to the style of the node, so the own background of a hovered node shows over the hover of the theme, and a class shows over the theme.
TEST_F(ComponentStyleTest, AppliesTheLayersOfTheDesignInOrder) {
    useStyledTheme();
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 100, "gap": 40, "children": [
        {"kind": "button", "id": "plain", "text": "Plain"},
        {"kind": "button", "id": "classed", "text": "Classed", "class": "quiet"},
        {"kind": "button", "id": "own", "text": "Own", "style": {"hovered": {"background": "#FF00C800"}}}
    ]})");
    // clang-format on
    frames(2);
    EXPECT_EQ(getBackground(*gui, "classed"), kClass.toRgba8());

    hover(*gui, "plain");
    EXPECT_EQ(getBackground(*gui, "plain"), kTheme.toRgba8());

    hover(*gui, "own");
    EXPECT_EQ(getBackground(*gui, "own"), kOwn.toRgba8());
    EXPECT_NE(getBackground(*gui, "plain"), kTheme.toRgba8());
}

// The theme roles of a component style and of a class reach the node and the nodes inside it, under the roles of its own style, follow a theme that changes a class alone and allocate nothing at rest.
TEST_F(ComponentStyleTest, AppliesTheThemeRolesOfEveryLayer) {
    frames(10);
    const std::size_t empty = trackFrames(10);
    useRoles(90, "#FF0000C8");
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 100, "gap": 40, "children": [
        {"kind": "column", "class": "roomy", "children": [{"kind": "button", "id": "classed", "text": "Classed"}, {"kind": "label", "text": "Inner", "style": {"color": "accent"}}]},
        {"kind": "column", "class": "roomy", "style": {"metrics": {"controlHeight": 60}}, "children": [{"kind": "button", "id": "own", "text": "Own"}, {"kind": "label", "text": "Mixed", "style": {"color": "accent"}}]},
        {"kind": "card", "children": [{"kind": "button", "id": "carded", "text": "Carded"}]}
    ]})");
    // clang-format on
    frames(10);
    EXPECT_FLOAT_EQ(getBounds(*gui, "classed").height, 90.0F);
    EXPECT_FLOAT_EQ(getBounds(*gui, "own").height, 60.0F);
    EXPECT_FLOAT_EQ(getBounds(*gui, "carded").height, 70.0F);
    EXPECT_EQ(findDrawnText(getUi(), "Inner").style.color.toRgba8(), kClass.toRgba8());
    EXPECT_EQ(findDrawnText(getUi(), "Mixed").style.color.toRgba8(), kClass.toRgba8());
    EXPECT_EQ(trackFrames(10), empty);

    useRoles(120, "#FFC8C800");
    frames(2);
    EXPECT_FLOAT_EQ(getBounds(*gui, "classed").height, 120.0F);
    EXPECT_FLOAT_EQ(getBounds(*gui, "own").height, 60.0F);
    EXPECT_EQ(findDrawnText(getUi(), "Inner").style.color.toRgba8(), kOther.toRgba8());
}

TEST_F(ComponentStyleTest, AppliesABlockWhileEveryStateOfItsKeyHolds) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 100, "children": [
        {"kind": "button", "id": "bold", "text": "Bold", "variant": "toolbar", "checked": true, "style": {
            "checked": {"background": "#FF0000C8"},
            "checked.hovered": {"background": "#FF00C800"},
            "pressed": {"background": "#FFC8C800"}
        }}
    ]})");
    // clang-format on
    frames(2);
    EXPECT_EQ(getBackground(*gui, "bold"), kClass.toRgba8());

    hover(*gui, "bold");
    EXPECT_EQ(getBackground(*gui, "bold"), kOwn.toRgba8());

    leave();
    EXPECT_EQ(getBackground(*gui, "bold"), kClass.toRgba8());
}

TEST_F(ComponentStyleTest, SwitchesConditionsWithTheWidthOfTheGui) {
    auto gui = mount(R"({"kind": "button", "id": "wide", "text": "Wide", "style": {"compact": {"background": "#FFC80000"}, "regular": {"background": "#FF00C800"}}})");
    getFixture().device().resize({1600.0F, 900.0F});
    frames(2);
    EXPECT_EQ(getBackground(*gui, "wide"), kOwn.toRgba8());

    getFixture().device().resize({360.0F, 780.0F});
    frames(2);
    EXPECT_EQ(getBackground(*gui, "wide"), kTheme.toRgba8());
}

TEST_F(ComponentStyleTest, FollowsTheColorsOfTheSystem) {
    auto gui = mount(R"({"kind": "button", "id": "mode", "text": "Mode", "style": {"light": {"background": "#FFC8C800"}, "dark": {"background": "#FF0000C8"}}})");
    getFixture().device().setTheme(platform::Theme::Light);
    frames(2);
    EXPECT_EQ(getBackground(*gui, "mode"), kOther.toRgba8());

    getFixture().device().setTheme(platform::Theme::Dark);
    frames(2);
    EXPECT_EQ(getBackground(*gui, "mode"), kClass.toRgba8());
}

// Text values pass to every node inside, as the text of nested elements does, while a node keeps its own.
TEST_F(ComponentStyleTest, PassesTextValuesToTheNodesInside) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "style": {"color": "#FF00C800"}, "children": [
        {"kind": "label", "text": "Inner"},
        {"kind": "label", "text": "Own", "style": {"color": "#FFC80000"}}
    ]})");
    // clang-format on
    frames(2);
    EXPECT_EQ(findDrawnText(getUi(), "Inner").style.color.toRgba8(), kOwn.toRgba8());
    EXPECT_EQ(findDrawnText(getUi(), "Own").style.color.toRgba8(), kTheme.toRgba8());
}

// A node that never changes its state holds the one style it shows, so a screen of many plain nodes stays small.
TEST_F(ComponentStyleTest, HoldsOneStyleForANodeThatNeverChangesItsState) {
    constexpr std::size_t kNodes = 200;
    std::string children;
    for (std::size_t index = 0; index < kNodes; ++index) {
        children += (index == 0 ? "" : ", ") + std::string(R"({"kind": "column"})");
    }

    const auto gui = mount(R"({"kind": "column", "children": [)" + children + "]}");
    const test::AllocationTracker tracker;
    frames(1);
    EXPECT_LT(tracker.getTotal() / kNodes, 4 * sizeof(ResolvedStyle::Part));
}

// Every state the node shows keeps its resolved style in the cache of the node, so a hover that comes back resolves nothing and allocates nothing more than frames without one.
TEST_F(ComponentStyleTest, HoversToACachedStyleWithoutAllocating) {
    auto gui = mount(R"({"kind": "column", "padding": 100, "children": [{"kind": "button", "id": "cached", "text": "Cached", "style": {"hovered": {"background": "#FF00C800", "radius": 12}}}]})");
    frames(2);
    for (int cycle = 0; cycle < 2; ++cycle) {
        hover(*gui, "cached");
        leave();
    }

    std::size_t idle = 0;
    {
        const test::AllocationTracker tracker;
        frames(8);
        idle = tracker.getTotal();
    }

    std::size_t hovering = 0;
    for (int cycle = 0; cycle < 2; ++cycle) {
        const test::AllocationTracker tracker;
        hover(*gui, "cached");
        leave();
        hovering += tracker.getTotal();
    }

    EXPECT_EQ(hovering, idle);
}

// A color repaints the node, while a value that takes room, such as the width of a border or a padding, lays it out again.
TEST_F(ComponentStyleTest, MarksPaintForAColorAndLayoutForAValueThatTakesRoom) {
    const ComponentStyle plain = read(R"({"background": "accent", "border": 1})");
    const ComponentStyle recolored = read(R"({"background": "danger", "border": {"width": 1, "color": "accent"}})");
    const ComponentStyle thicker = read(R"({"background": "accent", "border": 3})");
    const ComponentStyle padded = read(R"({"background": "accent", "border": 1, "padding": 8})");
    const ComponentStyle bigger = read(R"({"background": "accent", "border": 1, "size": 30})");
    EXPECT_EQ(ComponentStyle::compare(&plain, &recolored), Invalidation::kPaint);
    EXPECT_EQ(ComponentStyle::compare(&plain, &thicker), Invalidation::kLayout);
    EXPECT_EQ(ComponentStyle::compare(&plain, &padded), Invalidation::kLayout);
    EXPECT_EQ(ComponentStyle::compare(&plain, &bigger), Invalidation::kLayout);
    const ComponentStyle colored = read(R"({"background": "danger", "radius": 6})");
    EXPECT_EQ(ComponentStyle::compare(nullptr, &colored), Invalidation::kPaint);
    EXPECT_EQ(ComponentStyle::compare(&colored, nullptr), Invalidation::kPaint);
}

TEST_F(ComponentStyleTest, SetsTheStyleOfANodeFromCode) {
    auto gui = mount(R"({"kind": "column", "padding": 100, "children": [{"kind": "button", "id": "coded", "text": "Coded"}]})");
    frames(2);
    gui->setStyle("coded", read(R"({"background": "#FF00C800", "padding": [4, 30]})"));
    frames(2);
    EXPECT_EQ(getBackground(*gui, "coded"), kOwn.toRgba8());
    EXPECT_FLOAT_EQ(getComponent(*gui, "coded").getStyle().getNode().padding.value_or(math::Insets{}).left, 30.0F);

    EXPECT_THROW(gui->setStyle("missing", ComponentStyle{}), std::invalid_argument);
    EXPECT_THROW(gui->setStyle("coded", read(R"({"track": {"background": "accent"}})")), std::invalid_argument);
}

TEST_F(ComponentStyleTest, ReportsTheProblemsOfAStyle) {
    // clang-format off
    const std::vector<std::pair<std::string, std::string>> cases{
        {R"("big")", R"(The property "style" of a "button" must be a table of style values, parts and blocks of states and conditions.)"},
        {R"({"background": 3})", R"(The property "style.background" of a "button" must be a paint or a list of paints: a color such as "#FF2E7D32" or "accent", a gradient such as {gradient = "linear", stops = {"accent", "accentStrong"}}, or a theme surface such as {surface = "card"}.)"},
        {R"({"background": {"surface": "floor"}})", R"(The property "style.background" of a "button" names a surface that the theme does not have, such as {surface = "card"}.)"},
        {R"({"color": "loud"})", R"text(The property "style.color" of a "button" must be a color such as "#FF2E7D32", "oklch(0.7 0.15 250)" or {r = 1, g = 0.5, b = 0, a = 1}, a theme color such as "accent", or a color of the palette of the theme such as "palette.ocean".)text"},
        {R"({"elevation": 9})", R"(The property "style.elevation" of a "button" must be a level from 0 to 5 or a level of the theme such as "elevation.2".)"},
        {R"({"border": {"style": "wavy"}})", R"(The property "style.border" of a "button" must give its style as "solid", "dashed" or "dotted".)"},
        {R"({"border": {"thick": 2}})", R"(The property "style.border" of a "button" has the unknown key "thick".)"},
        {R"({"padding": {"left": 1, "start": 2}})", R"(The property "style.padding" of a "button" sets either "start" and "end" or "left" and "right", never both.)"},
        {R"({"padding": -2})", R"(The property "style.padding" of a "button" must be one, two or four non-negative numbers or spaces of the theme such as "space.medium", or a table of sides such as "top" and "start".)"},
        {R"({"hovered": 1})", R"(The property "style.hovered" of a "button" must be a table of the values of that case.)"},
        {R"({"hovered": {"label": {}}})", R"(The property "style.hovered.label" of a "button" is not a style value. A block holds values only and joins states and conditions with a dot, such as "selected.hovered".)"},
        {R"({"label": 1})", R"(The property "style.label" of a "button" must be a table, since a key that is not a style value, a state or a condition names a part.)"},
        {R"({"label": {"wobble": 1}})", R"(The property "style.label.wobble" of a "button" is not a style value, a state or a condition.)"},
        {R"({"appear": 0})", R"(The property "style.appear" of a "button" must be a table of the style values the node moves from as it appears or to as it disappears.)"},
        {R"({"disappear": {"opacity": 0, "transition": {"duration": 0.2}}})", R"(The property "style.disappear.transition" of a "button" is not a style value that a node appears from or disappears to.)"},
        {R"({"sizes": {}})", R"(The property "style.sizes" of a "button" names no part of a "button", whose parts are "focusRing", "icon" and "label".)"},
    };
    // clang-format on

    for (const auto& [style, message] : cases) {
        core::Json node = core::Json::object();
        node["kind"] = "button";
        node["style"] = core::Json::parse(style);

        try {
            static_cast<void>(getUi().createGui(node));
            ADD_FAILURE() << style;
        } catch (const std::invalid_argument& error) {
            EXPECT_EQ(std::string(error.what()), message);
        }
    }
}

// Apple Vision Pro is no iPhone, so a style of phones leaves it alone, while a pinch there still points as a finger does.
TEST_F(ComponentStyleTest, TellsAHeadsetFromAPhone) {
    getFixture().device().setSystemInfo({.os = platform::SystemInfo::Os::VisionOs, .deviceKind = platform::SystemInfo::DeviceKind::Headset});
    getFixture().restart();
    frames(1);

    const StyleKey conditions = getUi().getContext().getConditions();
    EXPECT_TRUE(conditions.has(StyleKey::Condition::Visionos));
    EXPECT_TRUE(conditions.has(StyleKey::Condition::Headset));
    EXPECT_TRUE(conditions.has(StyleKey::Condition::CoarsePointer));
    EXPECT_FALSE(conditions.has(StyleKey::Condition::Ios));
}

} // namespace haylen::ui
