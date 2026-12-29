#include <gtest/gtest.h>

#include <cstdint>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "platform/SystemStateService.hpp"
#include "runtime/Process.hpp"
#include "runtime/headless/Device.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::ui {

using Element = haylen::platform::AccessibilityElement;

class AccessibilityTreeTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.device().setAccessibilityTreeWanted(true);
        fixture.runLua("ui = require('haylen.ui') accessibility = require('haylen.accessibility')");
    }

    // Returns the element of the last tree the platform received whose label is the text.
    [[nodiscard]] const Element* find(std::string_view label) {
        const std::vector<haylen::platform::headless::Device::AccessibilityTree>& trees = fixture.device().getAccessibilityTrees();
        if (trees.empty()) {
            return nullptr;
        }

        for (const Element& element : trees.back().elements) {
            if (element.label == label) {
                return &element;
            }
        }

        return nullptr;
    }

    // Returns the element of the last tree whose label is the text, which throws when there is none, so a test never reads an element that is missing.
    [[nodiscard]] const Element& get(std::string_view label) {
        const Element* element = find(label);
        if (element == nullptr) {
            throw std::runtime_error("The last accessibility tree has no element \"" + std::string(label) + "\".");
        }

        return *element;
    }

    // Mounts a list of six rows inside a page that scrolls, under a header, so the page hides the end of the list, with a footer under the page.
    void mountListInPage() {
        // clang-format off
        fixture.runLua(R"(
            local rows = {}
            for index = 1, 6 do
                rows[index] = ui.button{id = 'row' .. index, text = 'Row ' .. index, height = 40}
            end
            gui = ui.mount(ui.column{gap = 0,
                ui.scroll{id = 'page', height = 200, ui.column{gap = 0,
                    ui.button{text = 'Header', height = 100},
                    ui.scroll{id = 'list', height = 160, ui.column{gap = 0, children = rows}},
                }},
                ui.button{text = 'Footer', height = 40},
            }, {placement = 'screen'})
        )");
        // clang-format on
        fixture.frames(3);
    }

    // Returns the element of the last tree that holds an element, which throws when the element has no parent there.
    [[nodiscard]] const Element& getParent(const Element& child) {
        for (const Element& element : getLastTree().elements) {
            if (element.id == child.parent) {
                return element;
            }
        }

        throw std::runtime_error("The element \"" + child.label + "\" has no parent in the last accessibility tree.");
    }

    [[nodiscard]] const haylen::platform::headless::Device::AccessibilityTree& getLastTree() {
        const std::vector<haylen::platform::headless::Device::AccessibilityTree>& trees = fixture.device().getAccessibilityTrees();
        if (trees.empty()) {
            throw std::runtime_error("The platform received no accessibility tree.");
        }

        return trees.back();
    }

    // A picture that the images of the tests show, so no image fails to load and stops the app.
    static constexpr std::string_view kMap = R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16"><rect width="16" height="16" fill="#3366FF"/></svg>)";

    test::LuaFixture fixture{{{"content/map.svg", std::string(kMap)}}};
};

TEST_F(AccessibilityTreeTest, DescribesEveryKindWithItsRoleLabelValueAndState) {
    // clang-format off
    fixture.runLua(R"(
        gui = ui.mount(ui.column{
            ui.pageHeader{title = 'Settings', caption = 'Audio'},
            ui.label{text = 'Choose how the game sounds.'},
            ui.button{id = 'play', text = 'Play'},
            ui.button{text = 'Locked', enabled = false},
            ui.toggle{text = 'Music', checked = true},
            ui.checkbox{text = 'Hints'},
            ui.slider{value = 0.25, decimals = 2, accessibilityLabel = 'Volume', accessibilityRoleDescription = 'Gauge'},
            ui.textField{value = 'Ana', placeholder = 'Name'},
            ui.secretField{value = 'abc', placeholder = 'Password'},
            ui.radioGroup{items = {{id = 'easy', text = 'Easy'}, {id = 'hard', text = 'Hard'}}, selected = 'hard', accessibilityLabel = 'Difficulty'},
            ui.segmentedControl{id = 'quality', items = {{id = 'low', text = 'Low'}, {id = 'medium', text = 'Medium'}, {id = 'high', text = 'High', enabled = false}}, selected = 'medium', accessibilityLabel = 'Quality'},
            ui.progress{value = 0.5, text = 'Download'},
            ui.slotGrid{accessibilityLabel = 'Bag', slots = {{id = 'one', accessibilityLabel = 'Potion', count = 3}, {id = 'two', accessibilityLabel = 'Empty slot'}}, selected = 'one'},
            ui.carousel{page = 2, height = 40, ui.label{text = 'Dawn'}, ui.label{text = 'Dusk'}, ui.label{text = 'Night'}},
            ui.image{image = 'map.svg'},
            ui.image{image = 'map.svg', accessibilityLabel = 'Map'},
            ui.richText{text = 'A [b]bold[/b] [lb]word[rb]'},
            ui.column{accessibilityHidden = true, ui.label{text = 'Hidden'}},
            ui.card{accessibilityLabel = 'Coins', accessibilityRole = 'text', accessibilityHint = 'Spent in the shop', ui.label{text = '12'}},
            ui.tree{items = {{id = 'maps', text = 'Maps', children = {{id = 'coast', text = 'Coast'}}}}, selected = 'coast', expanded = {'maps'}},
            ui.table{columns = {{text = 'Player'}, {text = 'Score'}}, rows = {{id = 'ana', cells = {'Ana', '120'}}}, selected = 'ana'},
        }, {placement = 'screen'})
    )");
    // clang-format on
    fixture.frames(3);
    ASSERT_EQ(fixture.engine().getError(), nullptr);

    const Element* header = find("Settings, Audio");
    ASSERT_NE(header, nullptr);
    EXPECT_EQ(header->role, Element::Role::Heading);
    EXPECT_EQ(get("Choose how the game sounds.").role, Element::Role::Text);
    const Element& play = get("Play");
    EXPECT_EQ(play.role, Element::Role::Button);
    EXPECT_EQ(play.actions, Element::Focus | Element::Activate);
    EXPECT_GT(play.bounds.width, 0.0F);
    EXPECT_EQ(get("Locked").states, Element::Disabled);
    EXPECT_EQ(get("Locked").actions, 0U);
    EXPECT_EQ(get("Music").role, Element::Role::Switch);
    EXPECT_TRUE(get("Music").has(Element::Checked));
    EXPECT_FALSE(get("Hints").has(Element::Checked));
    EXPECT_EQ(get("Volume").value, "0.25");
    EXPECT_EQ(get("Volume").role, Element::Role::Slider);
    EXPECT_EQ(get("Volume").roleDescription, "Gauge");
    EXPECT_TRUE(get("Volume").can(Element::Increment));
    EXPECT_EQ(get("Name").value, "Ana");
    EXPECT_EQ(get("Password").value, "•••");

    // The options of a radio group are elements inside the group.
    const Element& group = get("Difficulty");
    EXPECT_EQ(group.role, Element::Role::RadioGroup);
    EXPECT_EQ(get("Hard").parent, group.id);
    EXPECT_TRUE(get("Hard").has(Element::Checked));
    EXPECT_FALSE(get("Easy").has(Element::Checked));

    // The segments of a segmented control are too, and the picked one stands for the focus of the control.
    const Element& segments = get("Quality");
    EXPECT_EQ(segments.role, Element::Role::RadioGroup);
    EXPECT_EQ(get("Medium").parent, segments.id);
    EXPECT_EQ(get("Medium").role, Element::Role::RadioButton);
    EXPECT_TRUE(get("Medium").has(Element::Checked));
    EXPECT_EQ(get("Medium").actions, Element::Focus | Element::Activate);
    EXPECT_FALSE(get("Low").has(Element::Checked));
    EXPECT_EQ(get("Low").actions, Element::Activate);
    EXPECT_EQ(get("High").states, Element::Disabled);
    EXPECT_EQ(get("Download").value, "50%");

    // The slots of a grid read their name and their count, and the pages of a carousel tell where they stand.
    EXPECT_EQ(get("Potion, 3").parent, get("Bag").id);
    EXPECT_TRUE(get("Potion, 3").has(Element::Selected));
    EXPECT_FALSE(get("Empty slot").has(Element::Selected));
    EXPECT_EQ(get("Page").role, Element::Role::Slider);
    EXPECT_EQ(get("Page").value, "2 of 3");
    EXPECT_EQ(get("Page").actions, Element::Focus | Element::Increment | Element::Decrement);

    // Images are decorative until they have a label, hidden nodes leave their children out and the app names roles and hints of its own.
    EXPECT_EQ(get("Map").role, Element::Role::Image);
    EXPECT_EQ(get("A bold [word]").role, Element::Role::Text);
    EXPECT_EQ(find("Hidden"), nullptr);
    const Element& coins = get("Coins");
    EXPECT_EQ(coins.role, Element::Role::Text);
    EXPECT_EQ(coins.hint, "Spent in the shop");
    EXPECT_EQ(get("12").parent, coins.id);
    std::size_t images = 0;
    for (const Element& element : getLastTree().elements) {
        images += element.role == Element::Role::Image ? 1U : 0U;
    }

    EXPECT_EQ(images, 1U);

    // The rows of trees and tables are elements of their own, with their text and their state.
    EXPECT_TRUE(get("Maps").has(Element::Expanded));
    EXPECT_TRUE(get("Coast").has(Element::Selected));
    EXPECT_TRUE(get("Ana, 120").has(Element::Selected));
}

// The control of a form field reads by the label of the field instead of the placeholder it gives itself, a label that the app gives the control wins, and the label of the field names only its control and never a node after it.
TEST_F(AccessibilityTreeTest, ReadsTheControlOfAFormFieldByTheLabelOfTheField) {
    // clang-format off
    fixture.runLua(R"(
        gui = ui.mount(ui.form{
            ui.formField{label = 'Email', help = 'We never share it.', ui.textField{value = 'ana@island.dev', placeholder = 'you@example.com'}},
            ui.formField{label = 'Password', ui.row{ui.secretField{value = 'abc'}, ui.button{text = 'Show'}}},
            ui.formField{label = 'Title', ui.textField{placeholder = 'A title', accessibilityLabel = 'Title of the post'}},
            ui.textField{placeholder = 'Search'},
        }, {placement = 'screen'})
    )");
    // clang-format on
    fixture.frames(3);

    EXPECT_EQ(get("Email").role, Element::Role::TextField);
    EXPECT_EQ(get("Email").value, "ana@island.dev");
    EXPECT_EQ(find("you@example.com"), nullptr);
    EXPECT_EQ(get("Password").value, "•••");
    EXPECT_EQ(get("Show").role, Element::Role::Button);
    EXPECT_EQ(get("Title of the post").role, Element::Role::TextField);
    EXPECT_EQ(find("Title"), nullptr);
    EXPECT_EQ(get("Search").role, Element::Role::TextField);
}

TEST_F(AccessibilityTreeTest, SendsTheTreeOnlyWhenItChanges) {
    fixture.runLua("gui = ui.mount(ui.column{ui.label{id = 'score', text = 'Score 1'}}, {placement = 'screen'})");
    fixture.frames(3);
    const std::size_t sent = fixture.device().getAccessibilityTrees().size();
    EXPECT_GE(sent, 1U);
    fixture.frames(5);
    EXPECT_EQ(fixture.device().getAccessibilityTrees().size(), sent);

    fixture.runLua("gui:set('score', {text = 'Score 2'})");
    fixture.frames(2);
    EXPECT_EQ(fixture.device().getAccessibilityTrees().size(), sent + 1);
    EXPECT_NE(find("Score 2"), nullptr);

    // Nothing builds while neither the platform nor the app wants the tree.
    fixture.device().setAccessibilityTreeWanted(false);
    fixture.runLua("gui:set('score', {text = 'Score 3'})");
    fixture.frames(3);
    EXPECT_EQ(find("Score 3"), nullptr);
    fixture.runLua("accessibility.setTreeEnabled(true)");
    fixture.frames(3);
    EXPECT_NE(find("Score 3"), nullptr);
    EXPECT_EQ(fixture.lua("return tostring(accessibility.treeEnabled())"), "true");
}

TEST_F(AccessibilityTreeTest, PerformsTheActionsOfScreenReadersAndFollowsTheFocus) {
    // clang-format off
    fixture.runLua(R"(
        heard = {}
        gui = ui.mount(ui.column{
            ui.button{id = 'play', text = 'Play', onClick = function() heard[#heard + 1] = 'play' end},
            ui.slider{id = 'volume', value = 0.5, step = 0.1, accessibilityLabel = 'Volume', onChange = function(event) heard[#heard + 1] = string.format('%.1f', event.value) end},
            ui.radioGroup{id = 'mode', items = {{id = 'easy', text = 'Easy'}, {id = 'hard', text = 'Hard'}}, selected = 'easy', onChange = function(event) heard[#heard + 1] = event.selected end},
            ui.segmentedControl{id = 'quality', items = {{id = 'low', text = 'Low'}, {id = 'high', text = 'High'}}, selected = 'low', onChange = function(event) heard[#heard + 1] = event.selected end},
        }, {placement = 'screen'})
    )");
    // clang-format on
    fixture.frames(3);

    // A platform thread asks through the relay, and the UI performs the action at its next frame.
    haylen::platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = get("Play").id, .action = Element::Activate});
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return table.concat(heard, ' ')"), "play");
    EXPECT_EQ(fixture.lua("return ui.focused().id"), "play");
    EXPECT_TRUE(get("Play").has(Element::Focused));
    EXPECT_EQ(getLastTree().focused, get("Play").id);

    fixture.runLua("heard = {}");
    haylen::platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = get("Volume").id, .action = Element::Increment});
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return table.concat(heard, ' ')"), "0.6");
    EXPECT_EQ(get("Volume").value, "0.60");
    EXPECT_EQ(fixture.lua("return ui.focused().id"), "volume");

    // A press on a segment picks it, though the control takes the focus as a whole.
    fixture.runLua("heard = {}");
    haylen::platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = get("High").id, .action = Element::Activate});
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return table.concat(heard, ' ')"), "high");
    EXPECT_TRUE(get("High").has(Element::Checked));
    fixture.runLua("gui:command('quality', 'focus')");
    fixture.frames(3);
    EXPECT_EQ(getLastTree().focused, get("High").id);

    // Lua asks the way a screen reader does, and the focus of the UI moves the focus of the tree.
    fixture.runLua("heard = {} for _, element in ipairs(accessibility.elements()) do if element.label == 'Hard' then accessibility.perform(element.id, 'activate') end end");
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return table.concat(heard, ' ')"), "hard");
    EXPECT_TRUE(get("Hard").has(Element::Checked));
    fixture.runLua("gui:command('play', 'focus')");
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("for _, element in ipairs(accessibility.elements()) do if element.focused then return element.label end end"), "Play");
    EXPECT_EQ(fixture.lua("return tostring(accessibility.focused() ~= nil)"), "true");

    // An action for an element that is gone does nothing.
    haylen::platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = 12345, .action = Element::Activate});
    fixture.frames(2);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_NE(fixture.lua("accessibility.perform(1, 'shake')").find("The accessibility action \"shake\" is unknown."), std::string::npos);
}

// Elements cover only what their scroll area shows, so a touch or a tap that looks for a row by its place never lands on the button above the area, while the rows out of sight stay in the tree and come into view when a screen reader moves to them.
TEST_F(AccessibilityTreeTest, CoversOnlyWhatTheScrollAreaShows) {
    // clang-format off
    fixture.runLua(R"(
        local rows = {}
        for index = 1, 10 do
            rows[index] = ui.button{id = 'row' .. index, text = 'Row ' .. index, height = 40, onClick = function() pressed = (pressed or '') .. index end}
        end
        gui = ui.mount(ui.column{gap = 0,
            ui.button{text = 'Search', height = 40},
            ui.scroll{id = 'list', height = 100, ui.column{gap = 0, children = rows}},
        }, {placement = 'screen'})
    )");
    // clang-format on
    fixture.frames(3);
    fixture.runLua("gui:command('list', 'scrollTo', {offset = 60, animated = false})");
    fixture.frames(3);

    // The area shows the bottom half of the second row, the third and fourth rows whole, and nothing of the first and the last rows, which lie on its edges.
    const haylen::math::Rect2D search = get("Search").bounds;
    const haylen::math::Rect2D first = get("Row 1").bounds;
    const haylen::math::Rect2D second = get("Row 2").bounds;
    const haylen::math::Rect2D third = get("Row 3").bounds;
    const haylen::math::Rect2D fourth = get("Row 4").bounds;
    const haylen::math::Rect2D last = get("Row 10").bounds;
    EXPECT_FLOAT_EQ(first.height, 0.0F);
    EXPECT_FLOAT_EQ(first.y, second.y);
    EXPECT_GE(first.y, search.getBottom());
    EXPECT_FLOAT_EQ(second.height * 2.0F, third.height);
    EXPECT_FLOAT_EQ(second.getBottom(), third.y);
    EXPECT_FLOAT_EQ(fourth.height, third.height);
    EXPECT_FLOAT_EQ(last.height, 0.0F);
    EXPECT_FLOAT_EQ(last.y, fourth.getBottom());
    EXPECT_TRUE(search.intersection(first).isEmpty());
    EXPECT_EQ(get("Row 1").actions, Element::Focus | Element::Activate | Element::ScrollIntoView);

    // A screen reader that moves to the first row focuses it, and the focus scrolls it into view.
    haylen::platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = get("Row 1").id, .action = Element::Focus});
    fixture.frames(30);
    EXPECT_EQ(fixture.lua("return ui.focused().id"), "row1");
    EXPECT_FLOAT_EQ(get("Row 1").bounds.height, third.height);
    EXPECT_FLOAT_EQ(get("Row 1").bounds.y, search.getBottom());

    // A press reaches the last row while it lies out of sight, once, and brings it into view.
    haylen::platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = get("Row 10").id, .action = Element::Activate});
    fixture.frames(30);
    EXPECT_EQ(fixture.lua("return pressed"), "10");
    EXPECT_FLOAT_EQ(get("Row 10").bounds.height, third.height);
}

// A scroll and a collection are areas that scroll, which hold the elements of their content and cover what they show.
TEST_F(AccessibilityTreeTest, DescribesScrollsAndCollectionsAsScrollAreas) {
    // clang-format off
    fixture.runLua(R"(
        items = {}
        for index = 1, 20 do
            items[index] = {id = 'item' .. index, title = 'Item ' .. index}
        end
        gui = ui.mount(ui.column{gap = 0,
            ui.scroll{id = 'page', height = 100, accessibilityLabel = 'Page', ui.column{gap = 0, ui.button{text = 'Top', height = 40}, ui.button{text = 'Bottom', height = 200}}},
            ui.collection{id = 'list', height = 120, gap = 0, accessibilityLabel = 'Results', types = {row = {template = ui.label{part = 'title', bind = {text = 'title'}, height = 60}}}},
        }, {placement = 'screen'})
        gui:collection('list'):setItems(items)
    )");
    // clang-format on
    fixture.frames(3);

    const Element& page = get("Page");
    EXPECT_EQ(page.role, Element::Role::ScrollArea);
    EXPECT_FLOAT_EQ(page.bounds.height, 100.0F);
    EXPECT_EQ(get("Top").parent, page.id);
    EXPECT_EQ(get("Bottom").parent, page.id);
    const Element& results = get("Results");
    EXPECT_EQ(results.role, Element::Role::ScrollArea);
    EXPECT_FLOAT_EQ(results.bounds.height, 120.0F);
    EXPECT_EQ(get("Item 1").parent, results.id);
}

// An interactive cell of a collection is one element whose label merges the texts of its parts, which a screen reader reads as selected and activates as a press does, and the open rows of a tree table read as expanded.
TEST_F(AccessibilityTreeTest, ReadsEachInteractiveCellAsOneElement) {
    // clang-format off
    fixture.runLua(R"(
        gui = ui.mount(ui.column{gap = 0,
            ui.collection{id = 'list', height = 200, gap = 0, selection = 'single', accessibilityLabel = 'Results', onSelect = function(event) picked = event.item end,
                types = {row = {template = ui.row{height = 60, ui.label{part = 'title', bind = {text = 'title'}}, ui.label{part = 'price', bind = {text = 'price'}}}}}},
            ui.treeTable{id = 'files', height = 200, expanded = {'docs'}, columns = {{key = 'name', text = 'Name'}}, items = {
                {id = 'docs', name = 'Docs', children = {{id = 'guide', name = 'Guide'}}},
                {id = 'music', name = 'Music', children = {{id = 'song', name = 'Song'}}},
            }},
        }, {placement = 'screen'})
        gui:collection('list'):setItems({{id = 'tools', title = 'Tools', price = '4.50'}, {id = 'paint', title = 'Paint', price = '2.00'}})
    )");
    // clang-format on
    fixture.frames(3);

    const Element& tools = get("Tools, 4.50");
    EXPECT_EQ(tools.role, Element::Role::Button);
    EXPECT_EQ(tools.actions, Element::Focus | Element::Activate | Element::ScrollIntoView);
    EXPECT_EQ(tools.parent, get("Results").id);
    EXPECT_FALSE(tools.has(Element::Selected));
    EXPECT_EQ(find("Tools"), nullptr);
    EXPECT_EQ(find("4.50"), nullptr);

    haylen::platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = tools.id, .action = Element::Activate});
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return picked"), "tools");
    EXPECT_TRUE(get("Tools, 4.50").has(Element::Selected));
    EXPECT_FALSE(get("Paint, 2.00").has(Element::Selected));

    EXPECT_TRUE(get("Docs").has(Element::Expanded));
    EXPECT_EQ(get("Docs").role, Element::Role::Button);
    EXPECT_FALSE(get("Guide").has(Element::Expanded));
    EXPECT_FALSE(get("Music").has(Element::Expanded));
    EXPECT_EQ(find("Song"), nullptr);
}

// A link of a rich text is an element of its own inside the text, read by the words it covers, which a screen reader activates as a tap does.
TEST_F(AccessibilityTreeTest, ReadsAndActivatesTheLinksOfRichText) {
    // clang-format off
    fixture.runLua(R"(
        opened = {}
        gui = ui.mount(ui.column{
            ui.richText{id = 'intro', text = 'Read the [url=rules]house [b]rules[/b][/url] or [url]play[/url].', onLink = function(event) opened[#opened + 1] = event.link end},
        }, {placement = 'screen'})
    )");
    // clang-format on
    fixture.frames(3);

    const Element& rules = get("house rules");
    EXPECT_EQ(rules.role, Element::Role::Link);
    EXPECT_EQ(rules.actions, Element::Focus | Element::Activate);
    EXPECT_EQ(rules.parent, get("Read the house rules or play.").id);
    EXPECT_EQ(get("play").role, Element::Role::Link);

    haylen::platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = get("house rules").id, .action = Element::Activate});
    fixture.frames(3);
    haylen::platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = get("play").id, .action = Element::Activate});
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return table.concat(opened, ' ')"), "rules play");
}

// The words that a break, a cell or a drop cap sets apart on the screen read apart too, and the letter of a drop cap reads with its word.
TEST_F(AccessibilityTreeTest, ReadsRichTextTheWayItLooks) {
    // clang-format off
    fixture.runLua(R"(
        gui = ui.mount(ui.column{
            ui.richText{text = '[url=home][dropcap]H[/dropcap]ome[br]again[/url]\n[table=2][cell]Wood[/cell][cell]12[/cell][/table]'},
        }, {placement = 'screen'})
    )");
    // clang-format on
    fixture.frames(3);

    EXPECT_EQ(get("Home again").role, Element::Role::Link);
    EXPECT_EQ(get("Home again\nWood 12").role, Element::Role::Text);
}

// A text that reveals reads whole from its start, and its links join the elements as they show.
TEST_F(AccessibilityTreeTest, AddsTheLinksOfARevealAsTheyShow) {
    fixture.runLua("gui = ui.mount(ui.column{ui.richText{id = 'line', text = 'Ask the [url=keeper]keeper[/url].', revealSpeed = 0.1}}, {placement = 'screen'})");
    fixture.frames(3);
    EXPECT_EQ(get("Ask the keeper.").role, Element::Role::Text);
    EXPECT_EQ(find("keeper"), nullptr);

    fixture.runLua("gui:set('line', {visibleCharacters = -1})");
    fixture.frames(3);
    EXPECT_EQ(get("keeper").role, Element::Role::Link);
}

// A scroll that brings a row of a list into view brings it into view in the page around the list too, which hides the end of the list, with and without motion.
TEST_F(AccessibilityTreeTest, BringsANodeIntoViewInEveryScrollThatHoldsIt) {
    mountListInPage();
    EXPECT_FLOAT_EQ(get("Row 6").bounds.height, 0.0F);

    fixture.runLua("gui:command('list', 'scrollTo', {node = 'row6'})");
    fixture.frames(60);
    EXPECT_FLOAT_EQ(get("Row 6").bounds.height, get("Row 5").bounds.height);
    EXPECT_LE(get("Row 6").bounds.getBottom(), get("Footer").bounds.y);

    fixture.runLua("gui:command('page', 'scrollTo', {offset = 0, animated = false})");
    fixture.runLua("gui:command('list', 'scrollTo', {offset = 0, animated = false})");
    fixture.frames(3);
    EXPECT_FLOAT_EQ(get("Row 6").bounds.height, 0.0F);

    fixture.runLua("gui:command('list', 'scrollTo', {node = 'row6', animated = false})");
    fixture.frames(3);
    EXPECT_FLOAT_EQ(get("Row 6").bounds.height, get("Row 5").bounds.height);
}

// The focus that a screen reader moves to a row of a list that the page around it hides scrolls the row into view in the list and in the page.
TEST_F(AccessibilityTreeTest, BringsTheFocusIntoViewInEveryScrollThatHoldsIt) {
    mountListInPage();
    EXPECT_FLOAT_EQ(get("Row 6").bounds.height, 0.0F);

    haylen::platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = get("Row 6").id, .action = Element::Focus});
    fixture.frames(30);
    EXPECT_EQ(fixture.lua("return ui.focused().id"), "row6");
    EXPECT_FLOAT_EQ(get("Row 6").bounds.height, get("Row 5").bounds.height);
    EXPECT_LE(get("Row 6").bounds.getBottom(), get("Footer").bounds.y);
}

// A modal presentation hides the GUIs under it from screen readers, which reach its screen, the messages above it, the grabber of its sheet and the action of a message, though neither takes the focus.
TEST_F(AccessibilityTreeTest, ReachesThePresentationAndTheMessagesButNotWhatAModalCovers) {
    fixture.device().resize({480.0F, 1000.0F});
    // clang-format off
    fixture.runLua(R"(
        ui.setScaleMode('physical')
        undone = false
        gui = ui.mount(ui.column{ui.button{text = 'Under'}}, {placement = 'screen'})
        sheet = ui.present({build = function() return ui.column{ui.label{text = 'Queue'}} end}, {detents = {'medium', 'large'}})
        ui.showMessage{style = 'snackbar', text = 'The map was deleted.', action = 'Undo', duration = 0, onAction = function() undone = true end}
    )");
    // clang-format on
    fixture.frames(40);

    EXPECT_EQ(find("Under"), nullptr);
    EXPECT_NE(find("Queue"), nullptr);
    ASSERT_NE(find("The map was deleted. Undo"), nullptr);
    EXPECT_EQ(get("The map was deleted. Undo").role, Element::Role::Alert);
    ASSERT_NE(find("Sheet grabber"), nullptr);
    EXPECT_EQ(get("Sheet grabber").actions, Element::Activate);

    haylen::platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = get("Sheet grabber").id, .action = Element::Activate});
    fixture.frames(30);
    EXPECT_EQ(fixture.lua("return sheet.detent"), "2");

    haylen::platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = get("Undo").id, .action = Element::Activate});
    fixture.frames(30);
    EXPECT_EQ(fixture.lua("return tostring(undone)"), "true");

    fixture.runLua("sheet:dismiss()");
    fixture.frames(30);
    EXPECT_NE(find("Under"), nullptr);
}

// The answers of a dialog and of an alert reach screen readers and the focus in the order people read them, from the start of their row, while the main answer at the end starts with the focus.
TEST_F(AccessibilityTreeTest, ReadsTheAnswersOfADialogInTheOrderOfTheRow) {
    // clang-format off
    fixture.runLua(R"(
        gui = ui.mount(ui.dialog{title = 'Save the island?', buttons = {{id = 'cancel', text = 'Cancel'}, {id = 'later', text = 'Later'}, {id = 'save', text = 'Save', variant = 'primary'}}}, {placement = 'screen'})
    )");
    // clang-format on
    fixture.frames(3);

    const std::vector<haylen::platform::headless::Device::AccessibilityTree>& trees = fixture.device().getAccessibilityTrees();
    ASSERT_FALSE(trees.empty());
    std::vector<std::string> answers;
    for (const Element& element : trees.back().elements) {
        if (element.role == Element::Role::Button) {
            answers.push_back(element.label);
        }
    }

    EXPECT_EQ(answers, (std::vector<std::string>{"Cancel", "Later", "Save"}));
    EXPECT_LT(get("Cancel").bounds.x, get("Later").bounds.x);
    EXPECT_TRUE(get("Save").has(Element::Focused));
}

// Every item of the menus of a menu button, a context menu and a combo is a menu item that a screen reader reads, focuses and activates, and that covers only what the menu shows of it.
TEST_F(AccessibilityTreeTest, ReadsAndActivatesTheItemsOfMenus) {
    // clang-format off
    fixture.runLua(R"(
        heard = {}
        local files = {}
        for index = 1, 60 do
            files[index] = {id = 'file' .. index, text = 'File ' .. index}
        end
        gui = ui.mount(ui.column{
            ui.menuButton{id = 'help', text = 'Help', items = {{id = 'about', text = 'About'}, {id = 'legacy', text = 'Legacy', enabled = false}}, onSelect = function(event) heard[#heard + 1] = event.item end},
            ui.combo{id = 'language', items = {{id = 'en', text = 'English'}, {id = 'pt', text = 'Portuguese'}}, selected = 'pt', accessibilityLabel = 'Language'},
            ui.contextMenu{id = 'files', items = files, ui.button{text = 'Recent'}},
        }, {placement = 'screen'})
    )");
    // clang-format on
    fixture.frames(3);

    haylen::platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = get("Help").id, .action = Element::Activate});
    fixture.frames(3);
    EXPECT_EQ(get("About").role, Element::Role::MenuItem);
    EXPECT_EQ(get("About").actions, Element::Focus | Element::Activate);
    const Element& menu = getParent(get("About"));
    EXPECT_EQ(menu.role, Element::Role::Menu);
    EXPECT_EQ(get("Legacy").parent, menu.id);
    EXPECT_EQ(menu.parent, get("Help").id);
    EXPECT_TRUE(menu.bounds.contains(get("About").bounds));
    EXPECT_TRUE(get("Legacy").has(Element::Disabled));
    EXPECT_EQ(get("Legacy").actions, 0);

    // The focus of a screen reader moves the focus of the UI onto the item, and its activation picks it.
    haylen::platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = get("About").id, .action = Element::Focus});
    fixture.frames(3);
    EXPECT_TRUE(get("About").has(Element::Focused));
    haylen::platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = get("About").id, .action = Element::Activate});
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return table.concat(heard, ' ')"), "about");
    EXPECT_EQ(find("About"), nullptr);

    // The item of a combo that is chosen is the selected item of its menu.
    haylen::platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = get("Language").id, .action = Element::Activate});
    fixture.frames(3);
    EXPECT_EQ(get("Portuguese").role, Element::Role::MenuItem);
    EXPECT_EQ(getParent(get("Portuguese")).role, Element::Role::Menu);
    EXPECT_TRUE(get("Portuguese").has(Element::Selected));
    EXPECT_FALSE(get("English").has(Element::Selected));
    haylen::platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = get("English").id, .action = Element::Activate});
    fixture.frames(3);
    EXPECT_EQ(find("English"), nullptr);

    // A menu taller than the screen scrolls, and the items past its frame keep their elements without area.
    fixture.runLua("gui:command('files', 'open')");
    fixture.frames(3);
    EXPECT_EQ(get("File 1").role, Element::Role::MenuItem);
    EXPECT_GT(get("File 1").bounds.height, 0.0F);
    EXPECT_FLOAT_EQ(get("File 60").bounds.height, 0.0F);
}

// A color field reads its color, and its picker reads each channel as a slider in the unit people see and the color as a field of text, where the steps of a screen reader move a channel and change the color.
TEST_F(AccessibilityTreeTest, ReadsAndAdjustsTheChannelsOfTheColorPicker) {
    // clang-format off
    fixture.runLua(R"(
        heard = {}
        gui = ui.mount(ui.colorField{id = 'tint', value = '#FFFF0000', accessibilityLabel = 'Tint', onChange = function(event) heard[#heard + 1] = event.value end}, {placement = 'screen'})
    )");
    // clang-format on
    fixture.frames(3);
    EXPECT_EQ(get("Tint").value, "#FFFF0000");

    haylen::platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = get("Tint").id, .action = Element::Activate});
    fixture.frames(3);
    for (const std::string_view channel : {"Saturation", "Brightness", "Hue", "Opacity"}) {
        EXPECT_EQ(get(channel).role, Element::Role::Slider) << channel;
        EXPECT_EQ(get(channel).actions, Element::Focus | Element::Increment | Element::Decrement) << channel;
    }

    EXPECT_EQ(get("Hue").value, "0 degrees");
    EXPECT_EQ(get("Saturation").value, "100%");
    EXPECT_EQ(get("Opacity").value, "100%");
    EXPECT_EQ(get("Color").role, Element::Role::TextField);
    EXPECT_EQ(get("Color").value, "#FFFF0000");

    haylen::platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = get("Hue").id, .action = Element::Increment});
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return table.concat(heard, ' ')"), "#FFFF1500");
    EXPECT_EQ(get("Hue").value, "5 degrees");
    EXPECT_TRUE(get("Hue").has(Element::Focused));
    EXPECT_EQ(get("Color").value, "#FFFF1500");

    haylen::platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = get("Opacity").id, .action = Element::Decrement});
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return heard[#heard]"), "#F2FF1500");
    EXPECT_EQ(get("Opacity").value, "95%");
    EXPECT_EQ(get("Tint").value, "#F2FF1500");
}

// A field hands a reader its characters, words and lines with its selection, and takes the selection and the text that the reader asks for, while an alert tells its changes at once and a node takes the live setting of the app.
TEST_F(AccessibilityTreeTest, SelectsAndReplacesTheTextOfAFieldAndTellsLiveChanges) {
    // clang-format off
    fixture.runLua(R"(
        heard = {}
        gui = ui.mount(ui.column{
            ui.textField{id = 'name', value = 'Ana \u{E9}', placeholder = 'Name', onChange = function(event) heard[#heard + 1] = event.value end},
            ui.alert{title = 'Offline'},
            ui.label{text = 'Score 10', accessibilityLive = 'polite'},
        }, {placement = 'screen'})
    )");
    // clang-format on
    fixture.frames(3);

    const Element& field = get("Name");
    EXPECT_EQ(field.text.graphemes, (std::vector<std::uint32_t>{1, 1, 1, 1, 2}));
    EXPECT_EQ(field.text.wordStarts, (std::vector<std::uint32_t>{0, 4}));
    EXPECT_EQ(field.text.lineStarts, (std::vector<std::uint32_t>{0}));
    EXPECT_TRUE(field.can(Element::SetSelection));
    EXPECT_TRUE(field.can(Element::ReplaceText));
    EXPECT_EQ(get("Offline").live, Element::Live::Assertive);
    EXPECT_EQ(get("Score 10").live, Element::Live::Polite);

    haylen::platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = field.id, .action = Element::SetSelection, .selectionStart = 1, .selectionEnd = 3});
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return ui.focused().id"), "name");
    EXPECT_EQ(get("Name").text.selectionStart, 1U);
    EXPECT_EQ(get("Name").text.selectionEnd, 3U);

    haylen::platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = get("Name").id, .action = Element::ReplaceText, .selectionStart = 0, .selectionEnd = 3, .text = "Bia"});
    fixture.frames(3);
    EXPECT_EQ(get("Name").value, "Bia \xC3\xA9");
    EXPECT_EQ(fixture.lua("return heard[#heard]"), "Bia \xC3\xA9");
}

// A reader finds the long press on the controls that a listener or a context menu lies around, on a card that is no control and on the rows of a list, by the name that the app translates, and it reaches the innermost of them.
TEST_F(AccessibilityTreeTest, OffersTheLongPressWhereSomethingTakesIt) {
    // clang-format off
    fixture.runLua(R"(
        heard = {}
        local function rest(event) heard[#heard + 1] = event.id .. ':' .. event.item .. ':' .. tostring(event.device) end
        gui = ui.mount(ui.column{
            ui.button{id = 'plain', text = 'Plain'},
            ui.card{id = 'photo', width = 100, height = 40, accessibilityLabel = 'Photo', onLongPress = rest},
            ui.card{id = 'row', onLongPress = rest, ui.button{id = 'open', text = 'Open'}},
            ui.list{id = 'files', items = {{id = 'map', text = 'Map'}}, onLongPress = rest},
            ui.contextMenu{id = 'menu', items = {{id = 'copy', text = 'Copy'}}, ui.button{id = 'file', text = 'File'}},
        }, {placement = 'screen'})
    )");
    // clang-format on
    fixture.frames(3);
    EXPECT_FALSE(get("Plain").can(Element::LongPress));
    EXPECT_TRUE(get("Plain").longPressName.empty());
    for (const std::string_view label : {"Photo", "Open", "Map", "File"}) {
        SCOPED_TRACE(label);
        EXPECT_TRUE(get(label).can(Element::LongPress));
        EXPECT_EQ(get(label).longPressName, "Long press");
        haylen::platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = get(label).id, .action = Element::LongPress});
        fixture.frames(3);
    }

    EXPECT_EQ(fixture.lua("return table.concat(heard, ' ')"), "photo::nil row::nil files:map:nil");
    EXPECT_NE(find("Copy"), nullptr);
}

// A reader never reads the text of the last frame with the value that the app just set, and a value with bytes that are no text reads as the field shows it.
TEST_F(AccessibilityTreeTest, ReadsTheValueThatTheAppSetsInTheSameFrame) {
    fixture.runLua("gui = ui.mount(ui.textField{id = 'name', value = 'Ana', placeholder = 'Name'}, {placement = 'screen'})");
    fixture.frames(3);

    fixture.runLua("gui:set('name', {value = 'Beatriz'})");
    fixture.frames(1);
    EXPECT_EQ(get("Name").value, "Beatriz");
    EXPECT_EQ(get("Name").text.graphemes.size(), 7U);

    fixture.runLua("gui:set('name', {value = 'A\\xFF'})");
    fixture.frames(1);
    EXPECT_EQ(get("Name").value, "A\uFFFD");
    EXPECT_EQ(get("Name").text.graphemes, (std::vector<std::uint32_t>{1, 3}));
}

TEST_F(AccessibilityTreeTest, ReadsElementsAndAnnouncesFromLua) {
    fixture.runLua("gui = ui.mount(ui.column{ui.toggle{id = 'music', text = 'Music', checked = true}}, {placement = 'screen'})");
    fixture.frames(3);
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        for _, element in ipairs(accessibility.elements()) do
            if element.label == 'Music' then
                return table.concat({element.role, tostring(element.checked), tostring(element.disabled), table.concat(element.actions, ','), tostring(element.bounds.width > 0), tostring(element.parent)}, ' ')
            end
        end
    )"), "switch true false focus,activate true 0");
    // clang-format on

    fixture.runLua("accessibility.announce('Level 3 is ready.') accessibility.announce('Game over.', {interrupt = true})");
    const std::vector<haylen::platform::headless::Device::Announcement>& announcements = fixture.device().getAnnouncements();
    ASSERT_EQ(announcements.size(), 2U);
    EXPECT_EQ(announcements[0].text, "Level 3 is ready.");
    EXPECT_FALSE(announcements[0].interrupt);
    EXPECT_TRUE(announcements[1].interrupt);
    EXPECT_NE(fixture.lua("accessibility.announce('')").find("An announcement needs a text."), std::string::npos);
    EXPECT_NE(fixture.lua("accessibility.announce('Hi', {loud = true})").find("Unknown option \"loud\"."), std::string::npos);
    EXPECT_NE(fixture.lua("ui.mount(ui.label{text = 'x', accessibilityRole = 'robot'})").find("accessibilityRole"), std::string::npos);
}

} // namespace haylen::lua::ui
