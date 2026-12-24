#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/input/GamepadButton.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/localization/Catalog.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class CommandPaletteTest : public ::testing::Test, public test::UiFixture {
  protected:
    // Four commands, two of them with a group and a shortcut.
    // clang-format off
    static constexpr const char* kPalette = R"({"kind": "commandPalette", "id": "palette", "width": 400, "commands": [
        {"id": "stop", "text": "Stop", "group": "Run", "shortcut": "Shift+F5"},
        {"id": "open", "text": "Open project", "group": "File", "shortcut": "Ctrl+O"},
        {"id": "close", "text": "Close"},
        {"id": "save", "text": "Save", "shortcut": "Ctrl+S"}
    ]})";
    // clang-format on

    // The texts of every command of the tests, which tell the rows from the other texts the palette draws.
    static constexpr std::array<std::string_view, 7> kTexts{"Stop", "Open project", "Close", "Save", "Wipe the disk", "Parar", "Abrir projeto"};

    std::shared_ptr<Gui> mountPalette(const std::string& palette = kPalette) {
        auto gui = mount(R"({"kind": "column", "children": [)" + palette + "]}");
        frames(3);
        return gui;
    }

    // Gives the palette the focus, which its field takes to edit.
    void focusPalette(Gui& gui) {
        gui.command(getUi().getContext(), "palette", "focus", core::Json::object());
        frames(2);
    }

    // The texts of the commands that the rows show, from the top down.
    [[nodiscard]] std::vector<std::string> getRows() {
        std::vector<std::pair<float, std::string>> found;
        for (const DrawListPlayer::DrawnText& text : inspect(getUi()).texts) {
            if (std::ranges::find(kTexts, text.content) != kTexts.end()) {
                found.emplace_back(text.origin.y, text.content);
            }
        }

        std::ranges::sort(found);
        std::vector<std::string> rows;
        for (const auto& [top, content] : found) {
            rows.push_back(content);
        }

        return rows;
    }

    [[nodiscard]] core::Json getRecent(const Gui& gui) {
        const std::optional<core::Json> properties = gui.getProperties("palette");
        EXPECT_TRUE(properties.has_value());
        return properties ? properties->at("recent") : core::Json();
    }

    // Counts the events of a node by the id of the node and the name of the event, such as `palette:run`.
    [[nodiscard]] std::size_t countEvents(std::string_view name) const {
        return static_cast<std::size_t>(std::ranges::count(getEventNames(), name));
    }

    [[nodiscard]] std::string problem(const std::string& properties) {
        try {
            static_cast<void>(getUi().createGui(core::Json::parse(R"({"kind": "commandPalette", )" + properties + "}")));
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return "no error";
    }
};

TEST_F(CommandPaletteTest, RanksTheCommandsThatMatchTheQueryBestFirst) {
    auto gui = mountPalette();
    EXPECT_EQ(getRows(), (std::vector<std::string>{"Stop", "Open project", "Close", "Save"}));

    // The characters that start the text and its words weigh most, and the commands that lack one of them leave the list.
    gui->set("palette", {{"query", "op"}});
    frames(2);
    EXPECT_EQ(getRows(), (std::vector<std::string>{"Open project", "Stop"}));

    // Matches of one score keep the order of the commands.
    gui->set("palette", {{"query", "s"}});
    frames(2);
    EXPECT_EQ(getRows(), (std::vector<std::string>{"Stop", "Save", "Close"}));
}

// A query matches the translations of the texts, so a change of the language ranks the list again.
TEST_F(CommandPaletteTest, RanksTheCommandsAgainWhenTheLanguageChanges) {
    localization::Catalog& catalog = getEngine().getService<localization::Catalog>();
    catalog.add("en", core::JsonReader(core::Json::parse(R"({"stop": "Stop", "open": "Open project"})"), "locale/texts.json"));
    catalog.add("pt", core::JsonReader(core::Json::parse(R"({"stop": "Parar", "open": "Abrir projeto"})"), "locale/texts.json"));
    catalog.setLanguage("en");
    auto gui = mountPalette(R"({"kind": "commandPalette", "id": "palette", "width": 400, "query": "pa", "commands": [{"id": "stop", "text": {"key": "stop"}}, {"id": "open", "text": {"key": "open"}}]})");
    EXPECT_TRUE(getRows().empty());

    catalog.setLanguage("pt");
    frames(2);
    EXPECT_EQ(getRows(), (std::vector<std::string>{"Parar"}));
}

TEST_F(CommandPaletteTest, ShowsTheRecentCommandsFirstWhileTheQueryIsEmpty) {
    // clang-format off
    auto gui = mountPalette(R"({"kind": "commandPalette", "id": "palette", "width": 400, "recent": ["save", "missing", "close"], "commands": [
        {"id": "stop", "text": "Stop"}, {"id": "open", "text": "Open project"}, {"id": "close", "text": "Close"}, {"id": "save", "text": "Save"}
    ]})");
    // clang-format on
    EXPECT_EQ(getRows(), (std::vector<std::string>{"Save", "Close", "Stop", "Open project"}));

    // A query ranks every command by its match alone.
    gui->set("palette", {{"query", "o"}});
    frames(2);
    EXPECT_EQ(getRows(), (std::vector<std::string>{"Open project", "Stop", "Close"}));
}

TEST_F(CommandPaletteTest, RunsTheHighlightedCommandWithReturnAndMovesItToTheRecentOnes) {
    auto gui = mountPalette();
    focusPalette(*gui);
    type(U"o");
    frames();
    ASSERT_EQ(getRows(), (std::vector<std::string>{"Open project", "Stop", "Close"}));

    // The arrows move the highlight while the field keeps the keyboard, and return runs the command under it.
    key(input::Key::Down);
    key(input::Key::Enter);
    frames();
    EXPECT_EQ(findLastEvent("run").value, (core::Json{{"command", "stop"}}));
    EXPECT_EQ(getRecent(*gui), (core::Json::array({"stop"})));

    // The command that ran last leads the list once the query is empty.
    gui->set("palette", {{"query", ""}});
    frames(2);
    EXPECT_EQ(getRows(), (std::vector<std::string>{"Stop", "Open project", "Close", "Save"}));
}

// The space is a key of the accept action too, and while the field edits it types.
TEST_F(CommandPaletteTest, RunsTheHighlightedCommandWithTheAcceptOfAGamepad) {
    auto gui = mountPalette();
    focusPalette(*gui);
    button(input::GamepadButton::DpadDown);
    key(input::Key::Space);
    frames();
    EXPECT_EQ(countEvents("palette:run"), 0U);

    button(input::GamepadButton::South);
    frames();
    EXPECT_EQ(countEvents("palette:run"), 1U);
    EXPECT_EQ(findLastEvent("run").value, (core::Json{{"command", "open"}}));
}

TEST_F(CommandPaletteTest, RunsACommandThatThePersonPresses) {
    auto gui = mountPalette();
    click(findDrawnText(getUi(), "Save").origin + math::Vec2{4.0F, 4.0F});
    frames();
    EXPECT_EQ(findLastEvent("run").value, (core::Json{{"command", "save"}}));
    EXPECT_EQ(getRecent(*gui), (core::Json::array({"save"})));
}

TEST_F(CommandPaletteTest, KeepsTheRecentCommandsWithinTheirLimit) {
    auto gui = mountPalette(R"({"kind": "commandPalette", "id": "palette", "width": 400, "recentLimit": 2, "recent": ["save", "close"], "commands": [{"id": "stop", "text": "Stop"}, {"id": "close", "text": "Close"}, {"id": "save", "text": "Save"}]})");
    click(findDrawnText(getUi(), "Stop").origin + math::Vec2{4.0F, 4.0F});
    frames();
    EXPECT_EQ(getRecent(*gui), (core::Json::array({"stop", "save"})));
}

TEST_F(CommandPaletteTest, ShowsButNeverRunsADisabledCommand) {
    auto gui = mountPalette(R"({"kind": "commandPalette", "id": "palette", "width": 400, "commands": [{"id": "wipe", "text": "Wipe the disk", "enabled": false}, {"id": "save", "text": "Save"}]})");
    focusPalette(*gui);
    type(U"wipe");
    frames();
    ASSERT_EQ(getRows(), (std::vector<std::string>{"Wipe the disk"}));

    key(input::Key::Enter);
    click(findDrawnText(getUi(), "Wipe the disk").origin + math::Vec2{4.0F, 4.0F});
    frames();
    EXPECT_EQ(countEvents("palette:run"), 0U);
    EXPECT_TRUE(getRecent(*gui).empty());
}

TEST_F(CommandPaletteTest, ReportsADismissWhenThePersonCancelsTheField) {
    auto gui = mountPalette();
    focusPalette(*gui);
    type(U"s");
    key(input::Key::Escape);
    frames();
    EXPECT_EQ(countEvents("palette:dismiss"), 1U);
    EXPECT_EQ(countEvents("palette:run"), 0U);
}

// A native field edits the query on most platforms, and its up and down keys move through the list, also when the return key follows in the same frame.
TEST_F(CommandPaletteTest, RunsTheCommandThatTheKeysOfTheNativeFieldPick) {
    using Action = platform::TextInput::Action;
    getFixture().device().setNativeTextInput(true);
    auto gui = mountPalette();
    focusPalette(*gui);
    const auto& published = getFixture().device().getPlatformTextInput().getPublished();
    ASSERT_FALSE(published.empty());
    ASSERT_TRUE(published.back().options.rowMoves);
    for (const Action action : {Action::MoveRowDown, Action::MoveRowDown, Action::MoveRowUp, Action::Submit}) {
        getEngine().handleEvent({.type = platform::Event::Type::TextAction, .textEdit = {.field = published.back().id}, .textAction = action});
    }

    frames(2);
    EXPECT_EQ(findLastEvent("run").value, (core::Json{{"command", "open"}}));
}

TEST_F(CommandPaletteTest, ReportsProblemsOfTheCommands) {
    EXPECT_EQ(problem(R"("commands": 3)"), "The property \"commands\" of a \"commandPalette\" must be a list.");
    EXPECT_EQ(problem(R"("commands": [{"text": "Save"}])"), "The property \"commands\" of a \"commandPalette\" must hold objects with a non-empty string id.");
    EXPECT_EQ(problem(R"("commands": [{"id": "save", "text": "Save"}, {"id": "save", "text": "Save all"}])"), "The property \"commands\" of a \"commandPalette\" uses the command id \"save\" more than once.");
    EXPECT_EQ(problem(R"("commands": [{"id": "save"}])"), "The property \"commands\" of a \"commandPalette\" gives the command \"save\" no text.");
    EXPECT_EQ(problem(R"("commands": [{"id": "save", "text": "Save", "shortcut": 3}])"), "The property \"commands\" of a \"commandPalette\" gives the command \"save\" a shortcut that is not a string.");
    EXPECT_EQ(problem(R"("commands": [{"id": "save", "text": "Save", "enabled": "yes"}])"), "The property \"commands\" of a \"commandPalette\" gives the command \"save\" an \"enabled\" that is not a boolean.");
    EXPECT_EQ(problem(R"("commands": [{"id": "save", "text": "Save", "icon": "disk"}])"), "Unknown key \"icon\" in \"commandPalette.commands\".");
    EXPECT_EQ(problem(R"("recent": ["save", 3])"), "The property \"recent\" of a \"commandPalette\" must be a list of command ids.");
    EXPECT_EQ(problem(R"("recentLimit": 51)"), "The property \"recentLimit\" of a \"commandPalette\" must be from 0 to 50.");
}

} // namespace haylen::ui
