#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/CollectionItems.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/accessibility/AccessibilityProvider.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/accessibility/DrawnElements.hpp"
#include "haylen/ui/layers/Layer.hpp"
#include "platform/SystemStateService.hpp"
#include "runtime/Process.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class AccessibilityTreeTest : public ::testing::Test, public test::UiFixture {
  protected:
    using Element = platform::AccessibilityElement;

    // A map that a plugin draws without nodes, whose harbors screen readers read and press, and which writes down the actions it hears.
    class MapProvider final : public AccessibilityProvider {
      public:
        void describe(AccessibilityTree& tree, const Context& context) override {
            tree.addProvided(context, {.id = 1, .bounds = {100.0F, 100.0F, 200.0F, 100.0F}, .role = Element::Role::Group, .label = "North isle"});
            tree.addProvided(context, {.id = 2, .parent = 1, .bounds = {120.0F, 120.0F, 40.0F, 40.0F}, .role = Element::Role::Button, .label = "Harbor", .actions = Element::Activate});
        }

        bool perform(std::uint64_t element, Element::Action action) override {
            performed.emplace_back(element, action);
            return true;
        }

        std::vector<std::pair<std::uint64_t, Element::Action>> performed;
    };

    // A layer that grafts the elements of its provider under an element of its own.
    class MapLayer final : public Layer {
      public:
        explicit MapLayer(std::shared_ptr<MapProvider> mapProvider) : provider(std::move(mapProvider)) {}

        [[nodiscard]] int getOrder() const noexcept override {
            return 1;
        }

        void describeAccessibility(AccessibilityTree& tree, const Context& context) override {
            tree.graft(context, provider, 1, {0.0F, 0.0F, 400.0F, 300.0F}, Element::Role::Group, "Map");
        }

      private:
        std::shared_ptr<MapProvider> provider;
    };

    void SetUp() override {
        getFixture().device().setAccessibilityTreeWanted(true);
    }

    [[nodiscard]] const std::vector<Element>& getLastElements() {
        const auto& trees = getFixture().device().getAccessibilityTrees();
        if (trees.empty()) {
            throw std::runtime_error("The platform received no accessibility tree.");
        }

        return trees.back().elements;
    }

    // Returns the element with the label in the last tree, which throws when there is none, so a test never reads an element that is missing.
    [[nodiscard]] const Element& get(std::string_view label) {
        const std::vector<Element>& elements = getLastElements();
        const auto found = std::ranges::find(elements, label, &Element::label);
        if (found == elements.end()) {
            throw std::runtime_error("The accessibility tree has no element \"" + std::string(label) + "\".");
        }

        return *found;
    }

    // Asks an element for an action as the screen reader of the platform does, and waits until what it moves rests.
    void perform(std::string_view label, Element::Action action) {
        platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = get(label).id, .action = action});
        frames(kSettleFrames);
    }

    // A list whose view ends exactly where one of its rows ends.
    void mountRows() {
        auto gui = mount(R"({"kind": "column", "children": [{"kind": "collection", "id": "rows", "accessibilityLabel": "Rows", "height": 600, "gap": 0, "cacheAhead": 0, "cacheBehind": 0, "types": {"row": {"template": {"kind": "label", "bind": {"text": "title"}, "height": 60}, "estimatedSize": 60}}}]})");
        std::vector<CollectionItems::Item> items(kRowCount);
        for (int row = 0; row < kRowCount; ++row) {
            const std::string number = std::to_string(row + 1);
            items[static_cast<std::size_t>(row)] = {.id = number, .fields = {{"title", "Row " + number}}};
        }

        const auto source = std::make_shared<CollectionItems>();
        source->assign(std::move(items));
        gui->getCollection("rows").setSource(source);
        frames(4);
        rows = gui;
    }

    static constexpr int kRowCount = 200;
    static constexpr int kRowsInView = 10;
    // The frames that a page takes to rest, a second of them.
    static constexpr int kSettleFrames = 60;

    std::shared_ptr<Gui> rows;
    core::LifetimeSource owner;
};

// The id of an element comes from the handle of its node, so it lasts while the node changes, and the same tree in two GUIs gives every element an id of its own.
TEST_F(AccessibilityTreeTest, KeepsTheIdOfAnElementWhileItsNodeLives) {
    auto first = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "play", "text": "Play"}]})");
    auto second = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "play", "text": "Play"}]})");
    frames(2);
    const std::vector<Element>& elements = getLastElements();
    ASSERT_EQ(std::ranges::count(elements, std::string_view("Play"), &Element::label), 2);
    const auto play = std::ranges::find(elements, std::string_view("Play"), &Element::label);
    const auto other = std::ranges::find(play + 1, elements.end(), std::string_view("Play"), &Element::label);
    ASSERT_NE(other, elements.end());
    EXPECT_NE(play->id, other->id);

    const std::uint64_t id = play->id;
    first->set("play", {{"text", "Pause"}});
    frames(2);
    EXPECT_EQ(get("Pause").id, id);
}

// A scroll changes the offset of the area alone, and its content keeps the boxes it had in the area, which the screen reader cuts to what the area shows.
TEST_F(AccessibilityTreeTest, ScrollsTheContentOfAnAreaByItsOffset) {
    std::string buttons;
    for (int row = 1; row <= 10; ++row) {
        buttons += std::string(row > 1 ? ", " : "") + R"({"kind": "button", "text": "Row )" + std::to_string(row) + R"(", "height": 40})";
    }

    auto gui = mount(R"({"kind": "column", "children": [{"kind": "scroll", "id": "list", "height": 100, "accessibilityLabel": "List", "children": [{"kind": "column", "gap": 0, "children": [)" + buttons + "]}]}]}");
    frames(2);
    const Element list = get("List");
    const math::Rect2D third = get("Row 3").box;
    EXPECT_TRUE(list.has(Element::ClipsChildren));
    EXPECT_FLOAT_EQ(list.offset.y, 0.0F);

    gui->command(getUi().getContext(), "list", "scrollTo", {{"offset", 60}, {"animated", false}});
    frames(2);
    const auto& trees = getFixture().device().getAccessibilityTrees();
    const auto scrolled = std::ranges::find_if(trees, [&](const auto& tree) { return tree.changed == 1; });
    ASSERT_NE(scrolled, trees.end());

    const Element& moved = get("List");
    EXPECT_GT(moved.offset.y, 0.0F);
    EXPECT_FLOAT_EQ(get("Row 3").box.y, third.y - moved.offset.y);
    EXPECT_FLOAT_EQ(get("Row 1").bounds.height, 0.0F);
}

// An area offers a page toward each end that its content goes on to, and moves by its whole view as the lists of the systems do, also an area of texts that holds nothing to press.
TEST_F(AccessibilityTreeTest, PagesAnAreaForAScreenReader) {
    std::string lines;
    for (int line = 1; line <= 10; ++line) {
        lines += std::string(line > 1 ? ", " : "") + R"({"kind": "label", "text": "Line )" + std::to_string(line) + R"(", "height": 40})";
    }

    auto gui = mount(R"({"kind": "column", "children": [{"kind": "scroll", "id": "terms", "height": 100, "accessibilityLabel": "Terms", "children": [{"kind": "column", "gap": 0, "children": [)" + lines + "]}]}]}");
    frames(2);
    EXPECT_TRUE(get("Terms").can(Element::ScrollForward));
    EXPECT_FALSE(get("Terms").can(Element::ScrollBackward));

    const float page = get("Terms").box.height;
    EXPECT_FLOAT_EQ(get("Terms").scrollPosition, 0.0F);
    EXPECT_FLOAT_EQ(get("Terms").scrollShown, 0.25F);
    perform("Terms", Element::ScrollForward);
    EXPECT_FLOAT_EQ(get("Terms").offset.y, page);
    EXPECT_TRUE(get("Terms").can(Element::ScrollBackward));

    for (int step = 0; step < 10 && get("Terms").can(Element::ScrollForward); ++step) {
        perform("Terms", Element::ScrollForward);
    }

    EXPECT_FALSE(get("Terms").can(Element::ScrollForward));
    EXPECT_FLOAT_EQ(get("Terms").scrollPosition, 1.0F);
    EXPECT_GT(get("Line 10").bounds.height, 0.0F);
    perform("Terms", Element::ScrollBackward);
    EXPECT_TRUE(get("Terms").can(Element::ScrollForward));
}

// An element out of view comes into view through every area around it, so a reader that moves to a text inside a list on a page shows it on the screen.
TEST_F(AccessibilityTreeTest, BringsAnElementIntoViewThroughEveryAreaAroundIt) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "scroll", "height": 200, "accessibilityLabel": "Page", "children": [{"kind": "column", "gap": 0, "children": [
        {"kind": "spacer", "height": 500},
        {"kind": "scroll", "height": 100, "accessibilityLabel": "List", "children": [{"kind": "column", "gap": 0, "children": [
            {"kind": "spacer", "height": 400},
            {"kind": "label", "text": "Below", "height": 40}
        ]}]}
    ]}]}]})");
    // clang-format on
    frames(2);
    EXPECT_TRUE(get("Below").can(Element::ScrollIntoView));
    EXPECT_FALSE(get("Page").can(Element::ScrollIntoView));
    EXPECT_FLOAT_EQ(get("Below").bounds.height, 0.0F);

    perform("Below", Element::ScrollIntoView);
    EXPECT_FLOAT_EQ(get("Below").bounds.height, get("Below").box.height);
}

// A list holds only the rows around its view, so the row after the last one that shows is there before the reader moves to it, and each move brings the next one, up to the last of the list. A list whose rows end exactly at its edge shows no part of the next row, which is where a reader would otherwise leave the list.
TEST_F(AccessibilityTreeTest, WalksAListOfRowsThatItDoesNotHoldYet) {
    mountRows();
    EXPECT_THROW(static_cast<void>(get("Row 20")), std::runtime_error);

    for (int row = 1; row <= kRowCount; ++row) {
        const std::string label = "Row " + std::to_string(row);
        ASSERT_NO_THROW(static_cast<void>(get(label))) << label;
        perform(label, Element::ScrollIntoView);
        ASSERT_FLOAT_EQ(get(label).bounds.height, get(label).box.height) << label;
    }

    EXPECT_FALSE(get("Rows").can(Element::ScrollForward));
}

// A shelf that scrolls from side to side tells which end its content starts at, by the direction of its own column and not of the system, and a list that scrolls down starts at its top in every language.
TEST_F(AccessibilityTreeTest, TellsWhichSideAShelfStartsAt) {
    // clang-format off
    auto gui = mount(R"({"kind": "row", "children": [
        {"kind": "column", "direction": "leftToRight", "children": [{"kind": "scroll", "axis": "horizontal", "width": 200, "height": 60, "accessibilityLabel": "Songs", "children": [{"kind": "spacer", "width": 900, "height": 40}]}]},
        {"kind": "column", "direction": "rightToLeft", "children": [
            {"kind": "scroll", "axis": "horizontal", "width": 200, "height": 60, "accessibilityLabel": "Rooms", "children": [{"kind": "spacer", "width": 900, "height": 40}]},
            {"kind": "scroll", "width": 200, "height": 60, "accessibilityLabel": "Notes", "children": [{"kind": "spacer", "width": 100, "height": 900}]}
        ]}
    ]})");
    // clang-format on
    frames(2);
    EXPECT_TRUE(get("Songs").has(Element::Sideways));
    EXPECT_FALSE(get("Songs").has(Element::Mirrored));
    EXPECT_TRUE(get("Rooms").has(Element::Mirrored));
    EXPECT_FALSE(get("Notes").has(Element::Mirrored));
    for (const char* shelf : {"Songs", "Rooms"}) {
        EXPECT_TRUE(get(shelf).can(Element::ScrollForward)) << shelf;
        EXPECT_FALSE(get(shelf).can(Element::ScrollBackward)) << shelf;
    }
}

// A list tells how many items it has, also those that it does not hold, and which of them show, and each row tells its place among them wherever the list stands.
TEST_F(AccessibilityTreeTest, CountsTheItemsOfAListAndPlacesItsRows) {
    mountRows();
    EXPECT_EQ(get("Rows").itemCount, static_cast<std::uint32_t>(kRowCount));
    EXPECT_EQ(get("Rows").itemsShown, "1 to 10 of 200");
    perform("Rows", Element::ScrollForward);
    EXPECT_EQ(get("Rows").itemsShown, "11 to 20 of 200");

    EXPECT_EQ(get("Row 13").itemPlace, 13U);
    EXPECT_EQ(get("Row 13").parent, get("Rows").id);
}

// A list that holds an element for each of its items, also a container that the app names a list, counts them by itself.
TEST_F(AccessibilityTreeTest, CountsTheItemsThatAListHolds) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "list", "accessibilityLabel": "Isles", "items": [{"id": "n", "text": "North"}, {"id": "s", "text": "South"}, {"id": "e", "text": "East"}]},
        {"kind": "column", "accessibilityLabel": "Steps", "accessibilityRole": "list", "children": [{"kind": "label", "text": "Sail"}, {"kind": "label", "text": "Land"}]}
    ]})");
    // clang-format on
    frames(2);
    EXPECT_EQ(get("Isles").itemCount, 3U);
    EXPECT_EQ(get("South").itemPlace, 2U);
    EXPECT_EQ(get("Steps").itemCount, 2U);
    EXPECT_EQ(get("Land").itemPlace, 2U);
}

TEST_F(AccessibilityTreeTest, PagesThroughEveryRowOfAList) {
    mountRows();
    std::set<std::string> seen;
    int pages = 0;
    for (;; ++pages) {
        ASSERT_LE(pages, kRowCount);
        for (const Element& element : getLastElements()) {
            if (element.label.starts_with("Row ") && element.bounds.height > 0.0F) {
                seen.insert(element.label);
            }
        }

        if (!get("Rows").can(Element::ScrollForward)) {
            break;
        }

        perform("Rows", Element::ScrollForward);
    }

    EXPECT_EQ(seen.size(), static_cast<std::size_t>(kRowCount));
    EXPECT_EQ(pages, kRowCount / kRowsInView - 1);
}

// The list of a control hangs out of the area that scrolls the control, whose clip cuts nothing of it, so the options lie under no element that clips its children and keep the bounds that a person sees.
TEST_F(AccessibilityTreeTest, KeepsThePopupOfAControlOutOfTheAreaThatClipsIt) {
    auto gui = mount(R"({"kind": "column", "accessibilityLabel": "Page", "accessibilityRole": "group", "children": [{"kind": "scroll", "id": "list", "height": 100, "accessibilityLabel": "List", "children": [{"kind": "combo", "id": "size", "width": 300, "items": [{"id": "small", "text": "Small"}, {"id": "middle", "text": "Middle"}, {"id": "large", "text": "Large"}]}]}]})");
    frames(2);
    click(*gui, "size");
    frames(3);

    const Element& large = get("Large");
    EXPECT_GT(large.bounds.y, get("List").bounds.getMax().y);
    EXPECT_GT(large.bounds.height, 0.0F);

    const std::vector<Element>& elements = getLastElements();
    std::vector<std::string> above;
    for (std::uint64_t parent = large.parent; parent != 0;) {
        const auto holder = std::ranges::find(elements, parent, &Element::id);
        ASSERT_NE(holder, elements.end());
        EXPECT_FALSE(holder->has(Element::ClipsChildren));
        above.push_back(holder->label);
        parent = holder->parent;
    }
    EXPECT_EQ(above.back(), "Page");
}

// The elements of a provider lie under its graft point, and the actions of a screen reader on them reach the provider by the ids it gave them.
TEST_F(AccessibilityTreeTest, GraftsTheElementsOfAProviderUnderItsLayer) {
    auto provider = std::make_shared<MapProvider>();
    getUi().addLayer(std::make_shared<MapLayer>(provider), owner.getLifetime());
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "button", "text": "Play"}]})");
    frames(2);

    const Element& map = get("Map");
    const Element& isle = get("North isle");
    const Element& harbor = get("Harbor");
    EXPECT_EQ(isle.parent, map.id);
    EXPECT_EQ(harbor.parent, isle.id);
    EXPECT_NE(harbor.id, 2U);

    platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = harbor.id, .action = Element::Activate});
    frames(2);
    ASSERT_EQ(provider->performed.size(), 1U);
    EXPECT_EQ(provider->performed.front().first, 2U);
    EXPECT_EQ(provider->performed.front().second, Element::Activate);
}

// The elements that the app describes for what a node draws itself lie under the element of the node at the place of its content, describing the same elements again changes nothing, and an action of a screen reader on one reaches the app as an event of the node.
TEST_F(AccessibilityTreeTest, DescribesTheElementsThatANodeDrawsItself) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "playArea", "id": "board", "accessibilityLabel": "Board", "style": {"padding": 20}, "width": 300, "height": 200}]})");
    const std::vector<DrawnElements::Element> pieces{
        {.id = "rook", .bounds = {10.0F, 10.0F, 40.0F, 40.0F}, .role = Element::Role::Button, .label = "Rook", .actions = Element::Activate},
        {.id = "rookMoves", .parent = "rook", .bounds = {10.0F, 60.0F, 40.0F, 40.0F}, .role = Element::Role::Text, .label = "Three moves", .states = Element::Disabled},
    };
    gui->describeElements("board", pieces);
    frames(2);

    const Element& board = get("Board");
    const Element& rook = get("Rook");
    EXPECT_EQ(rook.parent, board.id);
    EXPECT_EQ(get("Three moves").parent, rook.id);
    EXPECT_TRUE(get("Three moves").has(Element::Disabled));
    const float density = board.bounds.width / getBounds(*gui, "board").width;
    EXPECT_NEAR(rook.bounds.x - board.bounds.x, 30.0F * density, 0.5F);
    EXPECT_NEAR(rook.bounds.width, 40.0F * density, 0.5F);

    const std::shared_ptr<DrawnElements> drawn = gui->find("board")->getDrawnElements();
    ASSERT_NE(drawn, nullptr);
    EXPECT_FALSE(drawn->set(pieces));

    platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = rook.id, .action = Element::Activate});
    frames(2);
    EXPECT_EQ(findLastEvent("accessibilityAction").value, (core::Json{{"element", "rook"}, {"action", "activate"}}));

    EXPECT_THROW(gui->describeElements("board", {{.id = "pawn", .parent = "king"}}), std::invalid_argument);
    EXPECT_THROW(gui->describeElements("board", {{.id = "pawn"}, {.id = "pawn"}}), std::invalid_argument);
    EXPECT_THROW(gui->describeElements("board", {{.id = "pawn", .actions = Element::ReplaceText}}), std::invalid_argument);

    gui->describeElements("board", {});
    frames(2);
    EXPECT_EQ(std::ranges::count(getLastElements(), std::string_view("Rook"), &Element::label), 0);
}

// The label of a settings row names its control, whose button keeps its own text as its value, and the crosses of a chip and of a window are buttons of their own.
TEST_F(AccessibilityTreeTest, NamesTheControlsOfSettingsRowsAndTheCrossesOfAChipAndAWindow) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "settingsRow", "label": "Subtitles", "children": [{"kind": "toggle", "id": "subtitles"}]},
        {"kind": "settingsRow", "label": "Account", "children": [{"kind": "button", "id": "account", "text": "Delete"}]},
        {"kind": "chip", "id": "wood", "text": "Wood", "removable": true},
        {"kind": "window", "id": "map", "title": "Map", "closable": true, "width": 300, "height": 200}
    ]})");
    // clang-format on
    frames(2);
    EXPECT_EQ(get("Subtitles").role, Element::Role::Switch);
    EXPECT_EQ(get("Account").role, Element::Role::Button);
    EXPECT_EQ(get("Account").value, "Delete");
    EXPECT_EQ(get("Remove").role, Element::Role::Button);
    EXPECT_EQ(get("Close").role, Element::Role::Button);
    EXPECT_EQ(get("Close").actions, Element::Focus | Element::Activate);

    // A window places itself while it draws, and its element covers it there.
    EXPECT_TRUE(get("Map").bounds.contains(get("Close").bounds.getCenter()));
}

// A button with an icon alone reads by its tooltip, and a control that has a name keeps it, with the tooltip as its hint.
TEST_F(AccessibilityTreeTest, NamesAControlWithoutANameByItsTooltip) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "button", "tooltip": "Settings"},
        {"kind": "button", "text": "Back", "tooltip": "Returns to the map"},
        {"kind": "slider", "accessibilityLabel": "Volume", "tooltip": "Volume"}
    ]})");
    // clang-format on
    frames(2);
    EXPECT_EQ(get("Settings").role, Element::Role::Button);
    EXPECT_TRUE(get("Settings").hint.empty());
    EXPECT_EQ(get("Back").hint, "Returns to the map");
    EXPECT_TRUE(get("Volume").hint.empty());
}

// The rows of an inspector show the name of the property beside its editor, so every control of the editor reads by that name, and the fields of one position tell their axes.
TEST_F(AccessibilityTreeTest, NamesTheEditorsOfAnInspectorByTheirProperty) {
    // clang-format off
    auto gui = mount(R"({"kind": "inspector", "id": "boat", "width": 700, "height": 500, "properties": [
        {"name": "speed", "label": "Speed", "type": "number", "min": 0, "max": 10},
        {"name": "place", "label": "Place", "type": "vec2"},
        {"name": "sail", "label": "Sail", "type": "choice", "choices": ["square", "lateen"]}
    ], "values": {"speed": 2, "place": [3, 4], "sail": "square"}})");
    // clang-format on
    frames(3);
    std::vector<std::pair<std::string, Element::Role>> controls;
    for (const Element& element : getLastElements()) {
        if (element.can(Element::Focus)) {
            controls.emplace_back(element.label, element.role);
        }
    }

    const std::vector<std::pair<std::string, Element::Role>> expected{{"Speed", Element::Role::Slider}, {"Speed", Element::Role::TextField}, {"Place, X", Element::Role::TextField}, {"Place, Y", Element::Role::TextField}, {"Sail", Element::Role::ComboBox}};
    EXPECT_EQ(controls, expected);
}

// A number field reads as a text field does, though its buttons take the focus before its text.
TEST_F(AccessibilityTreeTest, ReadsANumberFieldThatEditsAsATextField) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "numberField", "id": "price", "accessibilityLabel": "Price", "value": 25}]})");
    gui->command(getUi().getContext(), "price", "focus", core::Json::object());
    frames(4);
    const Element& price = get("Price");
    EXPECT_EQ(price.value, "25");
    EXPECT_NE(price.states & Element::Focused, 0);
    EXPECT_FALSE(price.text.graphemes.empty());
    EXPECT_NE(price.actions & Element::ReplaceText, 0);
}

// The focus that a page of text takes reads on its area, so a reader knows where the focus is while the directions scroll the page.
TEST_F(AccessibilityTreeTest, ReadsTheFocusOfAnAreaWithoutControls) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "button", "id": "top", "text": "Top", "autofocus": true},
        {"kind": "scroll", "accessibilityLabel": "Terms", "height": 200, "children": [{"kind": "spacer", "height": 900}]}
    ]})");
    // clang-format on
    frames(2);
    EXPECT_EQ(get("Terms").states & Element::Focused, 0);
    key(input::Key::Down);
    key(input::Key::Down);
    frames(2);
    EXPECT_NE(get("Terms").states & Element::Focused, 0);
}

// An editor tells the caret, the selection, the words and the lines of the text that shows, and takes the selection and the text of a screen reader, as a field does, also in the kinds over it.
TEST_F(AccessibilityTreeTest, ReadsAndMovesTheCaretOfAnEditor) {
    const std::string text = "one two\n\nmar\xC3\xA9";
    for (const std::string kind : {"textEditor", "codeEditor", "richTextEditor"}) {
        const core::Json editor{{"kind", kind}, {"id", "editor"}, {"accessibilityLabel", kind}, {"width", 600}, {"height", 300}, {"value", text}};
        auto gui = mount(core::Json{{"kind", "column"}, {"children", core::Json::array({editor})}}.dump());
        frames(3);
        const Element& read = get(kind);
        EXPECT_EQ(read.value, text) << kind;
        EXPECT_EQ(read.text.graphemes.size(), 13U) << kind;
        EXPECT_EQ(read.text.wordStarts, (std::vector<std::uint32_t>{0, 4, 9})) << kind;
        EXPECT_EQ(read.text.lineStarts, (std::vector<std::uint32_t>{0, 8, 9})) << kind;
        ASSERT_TRUE(read.can(Element::SetSelection)) << kind;

        // The end of the last word lies past a character of two bytes.
        platform::SystemStateService& system = platform::Process::getCurrent().getSystemState();
        system.reportAccessibilityAction({.element = read.id, .action = Element::SetSelection, .selectionStart = 9, .selectionEnd = 13});
        frames(3);
        EXPECT_EQ(get(kind).text.selectionStart, 9U) << kind;
        EXPECT_EQ(get(kind).text.selectionEnd, 13U) << kind;

        system.reportAccessibilityAction({.element = get(kind).id, .action = Element::ReplaceText, .selectionStart = 9, .selectionEnd = 13, .text = "four"});
        frames(3);
        EXPECT_EQ(get(kind).value, "one two\n\nfour") << kind;
        EXPECT_EQ(get(kind).text.selectionEnd, 13U) << kind;
        gui->setVisible(false);
        frames(2);
    }
}

// A long document reads the lines around the ones that show, so the characters count from the first of those lines, and the caret that a reader puts there lands in the document.
TEST_F(AccessibilityTreeTest, ReadsTheLinesOfALongDocumentWhereTheyShow) {
    std::string text;
    for (int line = 1; line <= 2000; ++line) {
        text += (line > 1 ? "\n" : "") + std::string("Line ") + std::to_string(line);
    }

    const core::Json editor{{"kind", "textEditor"}, {"id", "editor"}, {"accessibilityLabel", "Notes"}, {"width", 600}, {"height", 300}, {"value", text}};
    auto gui = mount(core::Json{{"kind", "column"}, {"children", core::Json::array({editor})}}.dump());
    frames(3);
    EXPECT_TRUE(get("Notes").can(Element::ScrollForward));
    EXPECT_LT(get("Notes").value.size(), text.size() / 4);

    gui->command(getUi().getContext(), "editor", "goToLine", {{"line", 1000}});
    frames(4);
    const std::size_t line = get("Notes").value.find("Line 1002");
    ASSERT_NE(line, std::string::npos);
    const auto start = static_cast<std::uint32_t>(line);
    platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = get("Notes").id, .action = Element::SetSelection, .selectionStart = start, .selectionEnd = start + 9});
    frames(3);
    const Element& read = get("Notes");
    EXPECT_EQ(read.value.substr(read.text.selectionStart, read.text.selectionEnd - read.text.selectionStart), "Line 1002");
}

// A cell that takes the focus whole is one element, whose name joins its pictures and its texts in the order they draw, each once, unless the cell names itself, and a control inside it stays an element of its own.
TEST_F(AccessibilityTreeTest, NamesACellByItsPicturesAndItsTexts) {
    // clang-format off
    auto gui = mount(R"({"kind": "collection", "id": "photos", "width": 400, "height": 600, "types": {
        "post": {"interactive": true, "template": {"kind": "row", "children": [
            {"kind": "image", "width": 40, "height": 40, "bind": {"accessibilityLabel": "photo"}},
            {"kind": "label", "bind": {"text": "title"}},
            {"kind": "button", "text": "Like"}
        ]}},
        "photo": {"template": {"kind": "image", "width": 40, "height": 40, "bind": {"accessibilityLabel": "photo"}}},
        "named": {"template": {"kind": "row", "accessibilityLabel": "Pinned", "children": [{"kind": "label", "text": "Rules"}]}}
    }})");
    // clang-format on
    const auto items = std::make_shared<CollectionItems>();
    items->assign({
        {.id = "a", .type = "post", .fields = {{"photo", "A harbor"}, {"title", "Morning"}}},
        {.id = "b", .type = "post", .fields = {{"photo", "Ana"}, {"title", "Ana"}}},
        {.id = "c", .type = "photo", .fields = {{"photo", "A lighthouse"}}},
        {.id = "d", .type = "named"},
    });
    gui->getCollection("photos").setSource(items);
    frames(4);

    std::vector<std::string> names;
    for (const Element& element : getLastElements()) {
        if (!element.label.empty()) {
            names.push_back(element.label);
        }
    }

    EXPECT_EQ(names, (std::vector<std::string>{"A harbor, Morning", "Like", "Ana", "Like", "A lighthouse", "Pinned"}));
}

// A node and an element that a node draws keep the role that behaves like them and carry the name of a role of their own, which a screen reader says in place of the name of the role.
TEST_F(AccessibilityTreeTest, NamesTheRolesThatTheAppGivesItsElements) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "slider", "id": "fuel", "accessibilityLabel": "Fuel", "accessibilityRoleDescription": "Gauge", "width": 300, "value": 0.5},
        {"kind": "playArea", "id": "board", "accessibilityLabel": "Board", "width": 300, "height": 200}
    ]})");
    // clang-format on
    gui->describeElements("board", {{.id = "dial", .bounds = {10.0F, 10.0F, 40.0F, 40.0F}, .role = Element::Role::Button, .roleDescription = "Dial", .label = "Heading"}});
    frames(2);

    EXPECT_EQ(get("Fuel").role, Element::Role::Slider);
    EXPECT_EQ(get("Fuel").roleDescription, "Gauge");
    EXPECT_EQ(get("Heading").role, Element::Role::Button);
    EXPECT_EQ(get("Heading").roleDescription, "Dial");
    EXPECT_TRUE(get("Board").roleDescription.empty());

    gui->set("fuel", {{"accessibilityRoleDescription", ""}});
    frames(2);
    EXPECT_TRUE(get("Fuel").roleDescription.empty());
}

} // namespace haylen::ui
