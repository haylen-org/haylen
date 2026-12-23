#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/tools/GuiInspector.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class GuiInspectorTest : public ::testing::Test, public test::UiFixture {
  protected:
    [[nodiscard]] GuiInspector& getInspector() {
        return getUi().getContext().getInspector();
    }

    [[nodiscard]] std::vector<GuiInspector::Node> collectNodes(const Gui& gui) {
        std::vector<GuiInspector::Node> nodes;
        getInspector().collectNodes(getUi().getContext(), gui, nodes);
        return nodes;
    }

    [[nodiscard]] static const GuiInspector::Node& findNode(const std::vector<GuiInspector::Node>& nodes, std::string_view id) {
        const auto found = std::ranges::find(nodes, id, &GuiInspector::Node::id);
        if (found == nodes.end()) {
            throw std::runtime_error("The inspector lists no node with the id \"" + std::string(id) + "\".");
        }

        return *found;
    }

    void hover(const Gui& gui, std::string_view id) {
        pointer(platform::Event::Type::MouseMove, getBounds(gui, id).getCenter());
        frames(2);
    }
};

TEST_F(GuiInspectorTest, ListsTheNodesOfAGuiInTheOrderOfItsTree) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "id": "panel", "padding": 20, "children": [
        {"kind": "row", "id": "bar", "children": [{"kind": "button", "id": "play", "text": "Play"}]},
        {"kind": "label", "id": "title", "text": "Title", "margin": {"top": 8, "start": 6}}
    ]})");
    // clang-format on
    frames(2);
    const std::vector<GuiInspector::Node> nodes = collectNodes(*gui);
    ASSERT_GE(nodes.size(), 4U);
    EXPECT_EQ(nodes[0].id, "panel");
    EXPECT_EQ(nodes[0].depth, 0U);
    EXPECT_EQ(nodes[1].id, "bar");
    EXPECT_EQ(nodes[1].depth, 1U);

    const GuiInspector::Node& play = findNode(nodes, "play");
    EXPECT_EQ(play.kind, "button");
    EXPECT_EQ(play.depth, 2U);
    EXPECT_EQ(play.bounds, getBounds(*gui, "play"));
    ASSERT_TRUE(play.constraints.has_value());
    ASSERT_TRUE(play.measured.has_value());
    EXPECT_GT(play.measured->x, 0.0F);

    EXPECT_FLOAT_EQ(nodes[0].padding.left, 20.0F);
    EXPECT_FLOAT_EQ(nodes[0].padding.bottom, 20.0F);
    const GuiInspector::Node& title = findNode(nodes, "title");
    EXPECT_FLOAT_EQ(title.margin.top, 8.0F);
    EXPECT_FLOAT_EQ(title.margin.left, 6.0F);
}

TEST_F(GuiInspectorTest, ReportsTheStatesAndTheClipOfANodeWhileItInspects) {
    // clang-format off
    auto gui = mount(R"({"kind": "scroll", "id": "list", "align": "start", "height": 120, "children": [{"kind": "column", "children": [
        {"kind": "button", "id": "first", "text": "First"},
        {"kind": "label", "text": "One", "height": 30},
        {"kind": "label", "id": "last", "text": "Last", "height": 80}
    ]}]})");
    // clang-format on
    frames(2);
    EXPECT_FALSE(findNode(collectNodes(*gui), "last").clip.has_value());

    getInspector().setInspecting(true);
    hover(*gui, "first");
    const std::vector<GuiInspector::Node> nodes = collectNodes(*gui);
    EXPECT_TRUE(findNode(nodes, "first").states.has(InteractionState::State::Hovered));

    const GuiInspector::Node& last = findNode(nodes, "last");
    ASSERT_TRUE(last.clip.has_value());
    EXPECT_FALSE(last.clip->contains(last.bounds));
}

// Every layer that sets a value lists it with the block it came from, and only the last one applies.
TEST_F(GuiInspectorTest, TellsTheLayerAndTheBlockOfEveryValueOfAStyle) {
    // clang-format off
    getUi().addTheme(getEngine(), core::JsonReader(core::Json::parse(R"({
        "name": "styled",
        "components": {"button": {"hovered": {"background": "#FFC80000"}}},
        "classes": {"quiet": {"background": "#FF0000C8"}}
    })"), "theme.json"));
    // clang-format on
    getUi().setTheme("styled");
    auto gui = mount(R"({"kind": "column", "padding": 100, "children": [{"kind": "button", "id": "own", "text": "Own", "class": "quiet", "style": {"hovered": {"background": "#FF00C800"}}}]})");
    frames(2);
    hover(*gui, "own");

    const GuiInspector::NodeStyle style = GuiInspector::inspectStyle(getUi().getContext(), getComponent(*gui, "own"));
    EXPECT_NE(style.key.find("hovered"), std::string::npos);

    std::vector<std::tuple<StyleLayer, std::string, std::string, bool>> backgrounds;
    for (const GuiInspector::StyleValue& value : style.values) {
        if (value.part.empty() && value.key == "background" && value.layer != StyleLayer::Kind) {
            backgrounds.emplace_back(value.layer, value.name, value.block, value.applied);
        }
    }

    // clang-format off
    const std::vector<std::tuple<StyleLayer, std::string, std::string, bool>> expected{
        {StyleLayer::Theme, "", "hovered", false},
        {StyleLayer::Class, "quiet", "", false},
        {StyleLayer::Node, "", "hovered", true},
    };
    // clang-format on
    EXPECT_EQ(backgrounds, expected);
}

TEST_F(GuiInspectorTest, ListsTheTransitionsInProgress) {
    auto gui = mount(R"({"kind": "column", "padding": 200, "children": [{"kind": "button", "id": "play", "text": "Play", "style": {"transition": {"duration": 0.5, "easing": [0, 0, 1, 1]}, "hovered": {"background": "#FF2E7D32"}}}]})");
    frames(2);
    hover(*gui, "play");

    const GuiInspector::NodeStyle style = GuiInspector::inspectStyle(getUi().getContext(), getComponent(*gui, "play"));
    const auto background = std::ranges::find(style.motions, "background", &GuiInspector::Motion::property);
    ASSERT_NE(background, style.motions.end());
    EXPECT_TRUE(background->part.empty());
    EXPECT_FLOAT_EQ(background->transition.duration, 0.5F);
    EXPECT_GT(background->elapsed, 0.0F);
    EXPECT_LT(background->elapsed, 0.5F);
}

TEST_F(GuiInspectorTest, FindsThePathToTheNodeThatHoldsTheFocus) {
    auto gui = mount(R"({"kind": "column", "id": "panel", "children": [{"kind": "row", "id": "bar", "children": [{"kind": "button", "id": "a", "text": "Alpha", "autofocus": true}, {"kind": "button", "id": "b", "text": "Beta"}]}]})");
    frames(2);
    std::vector<const Component*> path;
    GuiInspector::collectFocusPath(*gui, path);
    std::vector<std::string> ids;
    for (const Component* node : path) {
        ids.push_back(node->getId());
    }

    EXPECT_EQ(ids, (std::vector<std::string>{"panel", "bar", "a"}));

    std::vector<FocusNavigator::DrawnTarget> targets;
    getUi().getFocus().collectTargets(targets);
    const auto alpha = std::ranges::find(targets, std::string_view("a"), &FocusNavigator::DrawnTarget::node);
    const auto beta = std::ranges::find(targets, std::string_view("b"), &FocusNavigator::DrawnTarget::node);
    ASSERT_NE(alpha, targets.end());
    ASSERT_NE(beta, targets.end());
    EXPECT_TRUE(alpha->focused);
    EXPECT_FALSE(beta->focused);
    EXPECT_EQ(alpha->gui, gui.get());
}

TEST_F(GuiInspectorTest, LogsTheEventsOfTheNodesOnlyWhileItInspects) {
    auto gui = mount(R"({"kind": "column", "padding": 40, "children": [{"kind": "button", "id": "start", "text": "Start"}]})");
    frames(2);
    click(*gui, "start");
    EXPECT_TRUE(getInspector().getEvents().empty());

    getInspector().setInspecting(true);
    click(*gui, "start");
    ASSERT_FALSE(getInspector().getEvents().empty());
    const GuiInspector::Event& event = getInspector().getEvents().back();
    EXPECT_EQ(event.kind, "button");
    EXPECT_EQ(event.node, "start");
    EXPECT_EQ(event.name, "click");
    EXPECT_GT(event.frame, 0U);

    getInspector().setInspecting(false);
    EXPECT_TRUE(getInspector().getEvents().empty());
}

// A GUI at rest resolves no style and records no paint, while a hover resolves the style of the node and records the box of the node again and nothing else.
TEST_F(GuiInspectorTest, CountsTheStyleAndPaintWorkOfTheLastFrame) {
    auto gui = mount(R"({"kind": "column", "padding": 100, "children": [{"kind": "button", "id": "play", "text": "Play", "style": {"hovered": {"background": "#FF00C800"}}}]})");
    frames(4);
    const Context& context = getUi().getContext();
    EXPECT_EQ(context.getLastStyleStats().changes, 0U);
    EXPECT_EQ(context.getLastPaintStats().records, 0U);
    EXPECT_GT(context.getLastPaintStats().kept, 0U);

    pointer(platform::Event::Type::MouseMove, getBounds(*gui, "play").getCenter());
    std::uint32_t changes = 0;
    std::uint32_t highlights = 0;
    for (int frame = 0; frame < 3; ++frame) {
        frames(1);
        changes += context.getLastStyleStats().changes;
        highlights += context.getLastPaintStats().highlights;
    }

    EXPECT_GT(changes, 0U);
    EXPECT_GT(highlights, 0U);
}

} // namespace haylen::ui
