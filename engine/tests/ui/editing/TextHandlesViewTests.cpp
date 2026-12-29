#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "haylen/input/MouseButton.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/Ui.hpp"
#include "runtime/headless/TextInput.hpp"
#include "support/UiFixture.hpp"
#include "ui/editing/TextHandles.hpp"
#include "ui/editing/TextSession.hpp"

namespace haylen::ui {

// A finger edits the text of a field with the handles of touch editing: a tap places the caret, a finger held still selects a word, and the handles drag the ends of the selection with the loupe over the line.
class TextHandlesViewTest : public ::testing::Test {
  protected:
    void SetUp() override {
        ui.getFixture().device().setNativeTextInput(true);
        gui = ui.mount(R"({"kind": "column", "padding": 40, "children": [{"kind": "textField", "id": "name", "value": "Island tide", "width": 400}]})");
        ui.frames(2);
        getHandles().setStyle(TextHandles::Style::Standard);
        field = ui.getBounds(*gui, "name");
    }

    void tap(math::Vec2 point) {
        ui.touch(platform::Event::Type::TouchBegan, 1, point);
        ui.frames(1);
        ui.touch(platform::Event::Type::TouchEnded, 1, point);
        ui.frames(3);
    }

    void hold(math::Vec2 point) {
        ui.touch(platform::Event::Type::TouchBegan, 1, point);
        ui.frames(static_cast<int>(ui.getMetric(Theme::Metric::LongPressDuration) * 60.0F) + 4);
        ui.touch(platform::Event::Type::TouchEnded, 1, point);
        ui.frames(3);
    }

    TextHandles& getHandles() {
        return ui.getUi().getBackend().getTextSession().getHandles();
    }

    platform::headless::TextInput& getInput() {
        return ui.getFixture().device().getPlatformTextInput();
    }

    test::UiFixture ui;
    std::shared_ptr<Gui> gui;
    math::Rect2D field;
};

// A tap of a finger starts the editing with a drop under the caret, and typing hides it, as the keyboard took over.
TEST_F(TextHandlesViewTest, ShowsTheCaretHandleAfterATapUntilTyping) {
    tap(field.getCenter());
    ASSERT_TRUE(getInput().isEditing());
    ASSERT_EQ(getHandles().getShapes().size(), 1U);
    EXPECT_EQ(getHandles().getShapes()[0].handle, TextHandles::Handle::Caret);

    const platform::TextInput::Field edited = getInput().getPublished().back();
    ui.getEngine().handleEvent({.type = platform::Event::Type::TextEdited, .textEdit = {.field = edited.id, .revision = edited.revision, .text = "Island tides", .selectionStart = 12, .selectionEnd = 12}});
    ui.frames(2);
    EXPECT_TRUE(getHandles().getShapes().empty());
}

// A finger held still on a field selects the word under it with a handle at each end, and dragging the end handle extends the selection with the loupe over the line while the field keeps editing.
TEST_F(TextHandlesViewTest, SelectsAWordAndDragsItsEndWithTheLoupe) {
    hold({field.x + 24.0F, field.getCenter().y});
    ASSERT_TRUE(getInput().isEditing());
    EXPECT_EQ(getInput().getPublished().back().selectionStart, 0);
    EXPECT_EQ(getInput().getPublished().back().selectionEnd, 6);
    ASSERT_EQ(getHandles().getShapes().size(), 2U);

    const math::Vec2 knob = getHandles().getShapes()[1].center;
    ui.touch(platform::Event::Type::TouchBegan, 2, knob);
    ui.frames(2);
    for (int step = 1; step <= 4; ++step) {
        ui.touch(platform::Event::Type::TouchMoved, 2, knob + math::Vec2{60.0F * static_cast<float>(step), 0.0F});
        ui.frames(2);
    }

    EXPECT_EQ(getHandles().getDragged(), TextHandles::Handle::End);
    EXPECT_TRUE(getHandles().getLoupe(field.expanded(400.0F)));
    EXPECT_FALSE(getInput().getEditMenu()) << "The menu hides while the selection changes.";
    ui.touch(platform::Event::Type::TouchEnded, 2, knob + math::Vec2{240.0F, 0.0F});
    ui.frames(3);

    EXPECT_TRUE(getInput().isEditing());
    EXPECT_FALSE(getHandles().getDragged());
    EXPECT_EQ(getInput().getPublished().back().selectionStart, 0);
    EXPECT_EQ(getInput().getPublished().back().selectionEnd, 11);
    EXPECT_EQ(getHandles().getShapes().size(), 2U);

    // The menu comes back over the longer selection, as the menus of the systems do, without the command that selects what is selected already.
    ASSERT_TRUE(getInput().getEditMenu());
    const std::vector<platform::TextInput::EditCommand> rest{platform::TextInput::EditCommand::Cut, platform::TextInput::EditCommand::Copy, platform::TextInput::EditCommand::Paste};
    EXPECT_EQ(getInput().getEditMenu()->commands, rest);
}

// A finger held still on a word opens the edit menu of the system over the word, whose cut and select all the field carries out, while its paste stays the paste of the system into the native field.
TEST_F(TextHandlesViewTest, OpensTheEditMenuOfTheSystemOverTheWordAFingerHolds) {
    hold({field.x + 24.0F, field.getCenter().y});
    ASSERT_TRUE(getInput().isEditing());
    const std::optional<platform::headless::TextInput::EditMenu>& menu = getInput().getEditMenu();
    ASSERT_TRUE(menu.has_value());
    const std::vector<platform::TextInput::EditCommand> all{platform::TextInput::EditCommand::Cut, platform::TextInput::EditCommand::Copy, platform::TextInput::EditCommand::Paste, platform::TextInput::EditCommand::SelectAll};
    EXPECT_EQ(menu->commands, all);
    EXPECT_GT(menu->target.width, 0.0F);
    EXPECT_TRUE(getInput().getPublished().back().bounds.contains(menu->target.getCenter()));

    const std::uint64_t edited = menu->field;
    ui.getEngine().handleEvent({.type = platform::Event::Type::TextCommand, .textEdit = {.field = edited}, .textCommand = platform::TextInput::EditCommand::Cut});
    ui.frames(2);
    EXPECT_EQ(getInput().getPublished().back().text, " tide");
    EXPECT_EQ(ui.getFixture().device().getClipboard(), "Island");
    EXPECT_FALSE(getInput().getEditMenu().has_value());

    ui.getEngine().handleEvent({.type = platform::Event::Type::TextCommand, .textEdit = {.field = edited}, .textCommand = platform::TextInput::EditCommand::SelectAll});
    ui.frames(2);
    EXPECT_EQ(getInput().getPublished().back().selectionStart, 0);
    EXPECT_EQ(getInput().getPublished().back().selectionEnd, 5);
}

// A finger that taps a text area and right after it drags from the same place scrolls, which leaves the caret where the tap placed it, so the next letters replace nothing. A second tap selects the word as the finger lifts, and a third the paragraph.
TEST_F(TextHandlesViewTest, ScrollsWithAFingerThatDragsRightAfterATap) {
    ui.getFixture().device().setNativeTextInput(false);
    std::string lines = "Harbor light";
    for (int line = 0; line < 30; ++line) {
        lines += "\\nHarbor light";
    }

    auto page = ui.mount(R"({"kind": "column", "padding": 40, "children": [{"kind": "textArea", "id": "notes", "width": 400, "rows": 6, "value": ")" + lines + R"("}]})");
    ui.frames(2);
    const math::Vec2 word = ui.getBounds(*page, "notes").getMin() + math::Vec2{30.0F, 24.0F};
    tap(word);
    ASSERT_TRUE(getInput().isEditing());
    const platform::TextInput::Field placed = getInput().getPublished().back();

    ui.touch(platform::Event::Type::TouchBegan, 1, word);
    ui.frames(1);
    for (int step = 1; step <= 4; ++step) {
        ui.touch(platform::Event::Type::TouchMoved, 1, word - math::Vec2{0.0F, 10.0F * static_cast<float>(step)});
        ui.frames(1);
    }

    ui.touch(platform::Event::Type::TouchEnded, 1, word - math::Vec2{0.0F, 40.0F});
    ui.frames(60);
    EXPECT_EQ(getInput().getPublished().back().selectionStart, placed.selectionStart);
    EXPECT_EQ(getInput().getPublished().back().selectionEnd, placed.selectionStart);

    ui.type(U"sal");
    ui.frames(60);
    EXPECT_EQ(getInput().getPublished().back().text.size(), placed.text.size() + 3);

    // Typing hid the handle of the caret and brought the caret into view, so the taps land on the text.
    const math::Vec2 lower = word + math::Vec2{0.0F, 60.0F};
    tap(lower);
    ui.touch(platform::Event::Type::TouchBegan, 1, lower);
    ui.frames(1);
    EXPECT_EQ(getInput().getPublished().back().selectionStart, getInput().getPublished().back().selectionEnd) << "The word waits for the finger to lift.";
    ui.touch(platform::Event::Type::TouchEnded, 1, lower);
    ui.frames(3);
    EXPECT_EQ(getInput().getPublished().back().selectionEnd - getInput().getPublished().back().selectionStart, 6);

    tap(lower);
    EXPECT_EQ(getInput().getPublished().back().selectionEnd - getInput().getPublished().back().selectionStart, 12);
}

// A finger on a handle belongs to the handle, so a tap on it neither ends the editing nor moves the caret.
TEST_F(TextHandlesViewTest, KeepsEditingWhenAFingerTapsAHandle) {
    tap(field.getCenter());
    ASSERT_EQ(getHandles().getShapes().size(), 1U);
    const int caret = getInput().getPublished().back().selectionStart;

    tap(getHandles().getShapes()[0].center);
    EXPECT_TRUE(getInput().isEditing());
    EXPECT_EQ(getInput().getPublished().back().selectionStart, caret);
    EXPECT_EQ(getHandles().getShapes().size(), 1U);
}

// The edit menu of the UI lies over the window that holds its field and takes the pointer there, as it does over a field of the page.
TEST_F(TextHandlesViewTest, PicksACommandOfTheEditMenuOfAFieldInAWindow) {
    ui.getFixture().device().setNativeTextInput(false);
    auto window = ui.mount(R"({"kind": "window", "id": "notes", "title": "Notes", "x": 300, "y": 200, "width": 500, "height": 400, "children": [{"kind": "textField", "id": "note", "value": "Harbor light"}]})");
    ui.frames(2);
    const math::Vec2 point = ui.getBounds(*window, "note").getCenter();
    ui.pointer(platform::Event::Type::MouseMove, point);
    ui.frames(1);
    ui.pointer(platform::Event::Type::MouseDown, point, input::MouseButton::Right);
    ui.frames(1);
    ui.pointer(platform::Event::Type::MouseUp, point, input::MouseButton::Right);
    ui.frames(3);
    ASSERT_TRUE(ui.getUi().getBackend().getTextSession().getEditMenu().has_value());

    ui.click(test::UiFixture::findDrawnText(ui.getUi(), "Select All").origin + math::Vec2{4.0F, 4.0F});
    ui.frames(2);
    EXPECT_FALSE(ui.getUi().getBackend().getTextSession().getEditMenu().has_value());
    EXPECT_EQ(getInput().getPublished().back().selectionStart, 0);
    EXPECT_EQ(getInput().getPublished().back().selectionEnd, 12);
}

} // namespace haylen::ui
