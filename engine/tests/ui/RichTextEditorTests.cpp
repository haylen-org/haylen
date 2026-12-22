#include <gtest/gtest.h>

#include <exception>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

#include "haylen/core/Json.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/ui/Gui.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class RichTextEditorTest : public ::testing::Test, public test::UiFixture {
  protected:
    std::shared_ptr<Gui> mountEditor(const core::Json& editor) {
        core::Json node = editor;
        node["kind"] = "richTextEditor";
        node["id"] = "editor";
        node["width"] = 600;
        node["height"] = 400;
        return mount(core::Json{{"kind", "column"}, {"children", core::Json::array({node})}}.dump());
    }

    void run(Gui& gui, std::string_view name, const core::Json& arguments = core::Json::object()) {
        gui.command(getUi().getContext(), "editor", name, arguments);
        frames(2);
    }

    [[nodiscard]] std::string getProperty(const Gui& gui, std::string_view name) {
        const std::optional<core::Json> properties = gui.getProperties("editor");
        EXPECT_TRUE(properties.has_value());
        return properties ? properties->at(name).get<std::string>() : std::string();
    }
};

// Text typed inside a span takes its style, text typed after a character takes the style of that character, text typed at the start of a line takes the style of the character after it, and a style set at a caret styles the text typed there next.
TEST_F(RichTextEditorTest, StylesTextAcrossEdits) {
    auto gui = mountEditor({{"markup", "a[b]bc[/b]d"}});
    frames(2);
    EXPECT_THROW(static_cast<void>(findDrawnText(getUi(), "abcd")), std::exception);
    run(*gui, "focus");
    key(input::Key::Right);
    key(input::Key::Right);
    type(U"x");
    EXPECT_EQ(getProperty(*gui, "markup"), "a[b]bxc[/b]d");

    key(input::Key::End);
    run(*gui, "bold");
    type(U"y");
    EXPECT_EQ(getProperty(*gui, "markup"), "a[b]bxc[/b]d[b]y[/b]");

    key(input::Key::Home);
    type(U"z");
    EXPECT_EQ(getProperty(*gui, "markup"), "za[b]bxc[/b]d[b]y[/b]");
    EXPECT_EQ(getProperty(*gui, "value"), "zabxcdy");

    run(*gui, "undo");
    EXPECT_EQ(getProperty(*gui, "markup"), "a[b]bxc[/b]d[b]y[/b]");
}

// Every change of format takes a step of undo, and undo and redo bring the styles of each step back.
TEST_F(RichTextEditorTest, UndoesChangesOfFormat) {
    auto gui = mountEditor({{"markup", "one two"}});
    frames(2);
    run(*gui, "selectAll");
    run(*gui, "bold");
    run(*gui, "underline");
    EXPECT_EQ(getProperty(*gui, "markup"), "[b][u]one two[/u][/b]");

    run(*gui, "undo");
    EXPECT_EQ(getProperty(*gui, "markup"), "[b]one two[/b]");
    run(*gui, "undo");
    EXPECT_EQ(getProperty(*gui, "markup"), "one two");
    run(*gui, "redo");
    EXPECT_EQ(getProperty(*gui, "markup"), "[b]one two[/b]");

    run(*gui, "bold");
    run(*gui, "color", {{"color", "#E5484D"}});
    EXPECT_EQ(getProperty(*gui, "markup"), "[color=#FFE5484D]one two[/color]");
    run(*gui, "clearFormat");
    EXPECT_EQ(getProperty(*gui, "markup"), "one two");
}

// A new line in a list is an item of the same list, the numbers count the items of a run of numbered lines, and the command of a list turns lines that already are its items back into plain lines.
TEST_F(RichTextEditorTest, ContinuesListsAsThePersonTypes) {
    auto gui = mountEditor({{"markup", "[ol]One[/ol]"}});
    frames(2);
    run(*gui, "focus");
    key(input::Key::End);
    key(input::Key::Enter);
    type(U"Two");
    EXPECT_EQ(getProperty(*gui, "markup"), "[ol]One\nTwo[/ol]");

    run(*gui, "list", {{"kind", "numbered"}});
    EXPECT_EQ(getProperty(*gui, "markup"), "[ol]One[/ol]\nTwo");
    run(*gui, "list", {{"kind", "bullet"}});
    EXPECT_EQ(getProperty(*gui, "markup"), "[ol]One[/ol]\n[ul]Two[/ul]");
    run(*gui, "undo");
    run(*gui, "undo");
    EXPECT_EQ(getProperty(*gui, "markup"), "[ol]One\nTwo[/ol]");
}

// Markup that the editor writes reads back to the same text, styles and lists, empty items and an empty last line after a list included, and markup with what the editor does not edit is refused.
TEST_F(RichTextEditorTest, ReadsAndWritesMarkup) {
    const std::string markup = "[b]Title[/b]\n[ul]Milk\nBread[/ul]\n[ol]One[/ol]\n[ol start=2][/ol]\n[ol start=3]Three[/ol]\nA [url=https://haylen.dev]link[/url], [font=\"monospace\"][size=20][color=#FFE5484D]red[/color][/size][/font] and [lb]brackets[rb].\n[ul]Last[/ul]\n[p][/p]";
    auto gui = mountEditor({{"markup", markup}});
    frames(2);
    EXPECT_EQ(getProperty(*gui, "markup"), markup);
    EXPECT_EQ(getProperty(*gui, "value"), "Title\nMilk\nBread\nOne\n\nThree\nA link, red and [brackets].\nLast\n");

    EXPECT_THROW(gui->set("editor", {{"markup", "[table=1][cell]x[/cell][/table]"}}), std::invalid_argument);
    EXPECT_THROW(gui->set("editor", {{"markup", "[ul][ul]x[/ul][/ul]"}}), std::invalid_argument);
    EXPECT_THROW(gui->set("editor", {{"markup", "[wave]x[/wave]"}}), std::invalid_argument);
    EXPECT_THROW(gui->set("editor", {{"markup", "[b]x"}}), std::invalid_argument);
    EXPECT_EQ(getProperty(*gui, "markup"), markup);
}

} // namespace haylen::ui
