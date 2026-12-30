#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/AppTextField.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/SystemInfo.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/NodeEvent.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "runtime/headless/Device.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "support/RecordedEvent.hpp"
#include "support/UiFixture.hpp"
#include "ui/editing/TextSession.hpp"

namespace haylen::ui {

// Drives text fields as a native field of the platform would, through the recording text input of the headless platform.
class TextFieldTest : public ::testing::Test {
  protected:
    using TextInput = platform::TextInput;

    TextFieldTest() {
        fixture.device().setNativeTextInput(true);
        // clang-format off
        connection = getUi().events.connect([this](Gui&, const NodeEvent& event) {
            const test::RecordedEvent recorded = test::RecordedEvent::record(event);
            if (recorded.name != "focus" && recorded.name != "blur") {
                events.push_back(recorded.id + ":" + recorded.name + " " + recorded.value.dump());
            }
        });
        // clang-format on
    }

    core::Engine& getEngine() {
        return fixture.engine();
    }
    Ui& getUi() {
        return getEngine().getService<Ui>();
    }
    platform::headless::TextInput& getInput() {
        return fixture.device().getPlatformTextInput();
    }
    // The last event that a field reported, which throws before any field reported one.
    const std::string& getLastEvent() const {
        if (events.empty()) {
            throw std::runtime_error("No field reported an event.");
        }

        return events.back();
    }

    // The last state of the edited field that the platform received, which throws before any field published one.
    const TextInput::Field& getPublished() {
        const std::vector<TextInput::Field>& published = getInput().getPublished();
        if (published.empty()) {
            throw std::runtime_error("No field published its state to the text input of the platform.");
        }

        return published.back();
    }

    std::shared_ptr<Gui> mount(const std::string& json) {
        auto gui = getUi().createGui(core::Json::parse(json), Placement::Screen);
        getUi().mount(gui);
        fixture.frames(1);
        return gui;
    }

    void focus(Gui& gui, const std::string& id) {
        gui.command(getUi().getContext(), id, "focus", core::Json::object());
        fixture.frames(2);
    }

    void send(platform::Event event) {
        getEngine().handleEvent(event);
        fixture.frames(2);
    }

    void edit(std::string text, int selectionStart, int selectionEnd, int compositionStart = -1, int compositionEnd = -1) {
        const TextInput::Field& field = getPublished();
        send({.type = platform::Event::Type::TextEdited, .textEdit = {.field = field.id, .revision = field.revision, .text = std::move(text), .selectionStart = selectionStart, .selectionEnd = selectionEnd, .compositionStart = compositionStart, .compositionEnd = compositionEnd}});
    }

    void act(TextInput::Action action) {
        send({.type = platform::Event::Type::TextAction, .textEdit = {.field = getPublished().id}, .textAction = action});
    }

    // Presses a key the way a physical keyboard does, with the character it types in the same frame as the key.
    void press(input::Key key, char32_t character, input::KeyModifiers modifiers = {}) {
        getEngine().handleEvent({.type = platform::Event::Type::KeyDown, .key = key, .modifiers = modifiers});

        if (character != 0) {
            getEngine().handleEvent({.type = platform::Event::Type::Character, .modifiers = modifiers, .character = character});
        }

        fixture.frames(1);
        getEngine().handleEvent({.type = platform::Event::Type::KeyUp, .key = key, .modifiers = modifiers});
        fixture.frames(1);
    }

    // Returns the place of a point of the UI in framebuffer pixels, where the events of the mouse lie.
    math::Vec2 toFramebuffer(math::Vec2 point) {
        return getEngine().getService<graphics::Viewport>().toFramebuffer(point + getEngine().getService<graphics::Viewport>().getVisibleRect().getMin());
    }

    test::EngineFixture fixture;
    std::vector<std::string> events;
    core::Connection connection;
};

// A device that draws few frames a second hands the UI several edits at once, whose steps of undo stay the ones that the person made.
TEST_F(TextFieldTest, KeepsTheStepsOfUndoOfEditsWithinOneFrame) {
    struct State {
        std::string_view text;
        int caret;
    };
    struct Case {
        std::string_view description;
        std::vector<State> states;
        std::string_view typed;
        std::string_view undone;
    };
    // clang-format off
    const std::array cases = {
        Case{"a deletion after letters", {{"o", 1}, {"oi", 2}, {"o", 1}}, "o", "oi"},
        Case{"a correction of the keyboard, which joins the word that it follows", {{"teh", 3}, {"the ", 4}}, "the ", ""},
        Case{"letters whose caret arrives after their text", {{"o", 0}, {"o", 1}, {"oi", 1}, {"oi", 2}}, "oi", ""},
    };
    // clang-format on

    for (const Case& entry : cases) {
        SCOPED_TRACE(entry.description);
        auto gui = mount(R"({"kind": "textField", "id": "name"})");
        focus(*gui, "name");

        const TextInput::Field field = getPublished();
        for (const State& state : entry.states) {
            getEngine().handleEvent({.type = platform::Event::Type::TextEdited, .textEdit = {.field = field.id, .revision = field.revision, .text = std::string(state.text), .selectionStart = state.caret, .selectionEnd = state.caret}});
        }

        fixture.frames(2);
        act(TextInput::Action::Undo);
        EXPECT_EQ(getPublished().text, entry.undone);
        act(TextInput::Action::Redo);
        EXPECT_EQ(getPublished().text, entry.typed);
        EXPECT_EQ(getPublished().selectionEnd, entry.states.back().caret);
        getUi().unmount(*gui);
    }
}

TEST_F(TextFieldTest, TakesTheKeyboardFromTheFieldOfTheAppAndGivesItBack) {
    auto gui = mount(R"({"kind": "textField", "id": "name", "value": "Ana"})");
    input::AppTextField& appField = getEngine().getService<input::AppTextField>();
    appField.edit({.text = "abc", .selectionStart = 3, .selectionEnd = 3, .bounds = {10.0F, 10.0F, 200.0F, 40.0F}});
    EXPECT_EQ(getPublished().id, input::AppTextField::kField);

    // The field of the UI takes the keyboard, and what the app gives meanwhile waits.
    focus(*gui, "name");
    EXPECT_NE(getPublished().id, input::AppTextField::kField);
    EXPECT_FALSE(appField.isEditing());
    const std::size_t published = getInput().getPublished().size();
    appField.edit({.text = "abcd", .selectionStart = 4, .selectionEnd = 4, .bounds = {10.0F, 10.0F, 200.0F, 40.0F}});
    fixture.frames(1);
    EXPECT_EQ(getInput().getPublished().size(), published);

    // Once the UI lets go, the field of the app edits again with what the app gave last.
    getUi().getContext().getItems().clearActive();
    fixture.frames(1);
    EXPECT_TRUE(getInput().isEditing());
    EXPECT_EQ(getPublished().id, input::AppTextField::kField);
    EXPECT_EQ(getPublished().text, "abcd");
    EXPECT_TRUE(appField.isEditing());

    // The app ending its field leaves a field of the UI that edits alone.
    focus(*gui, "name");
    appField.finish();
    EXPECT_TRUE(getInput().isEditing());
}

TEST_F(TextFieldTest, StopsEditingWhenTheAppRestarts) {
    auto gui = mount(R"({"kind": "textField", "id": "name", "value": "Ana"})");
    focus(*gui, "name");
    ASSERT_TRUE(getInput().isEditing());
    fixture.restart();
    EXPECT_FALSE(getInput().isEditing());

    getEngine().getService<input::AppTextField>().edit({.text = "abc"});
    ASSERT_TRUE(getInput().isEditing());
    fixture.restart();
    EXPECT_FALSE(getInput().isEditing());
}

TEST_F(TextFieldTest, AppliesEditsOfTheCurrentRevisionOnly) {
    auto gui = mount(R"({"kind": "textField", "id": "name", "value": "Ana"})");
    focus(*gui, "name");
    const std::uint64_t revision = getPublished().revision;
    const std::uint64_t id = getPublished().id;
    events.clear();

    edit("Ana é", 5, 5);
    EXPECT_EQ(events, std::vector<std::string>{R"(name:change {"value":"Ana é"})"});
    EXPECT_EQ(getPublished().revision, revision) << "An edit of the platform is no change of the UI.";
    EXPECT_EQ(getPublished().text, "Ana é");
    EXPECT_EQ(getPublished().selectionStart, 5) << "Selections count code points.";

    // An edit against an older revision or another field answers a text the field no longer shows.
    send({.type = platform::Event::Type::TextEdited, .textEdit = {.field = id, .revision = revision - 1, .text = "stale"}});
    send({.type = platform::Event::Type::TextEdited, .textEdit = {.field = id + 1, .revision = revision, .text = "other"}});
    EXPECT_EQ(events.size(), 1U);

    edit("Ana é", 0, 3);
    EXPECT_EQ(events.size(), 1U);
    EXPECT_EQ(getPublished().selectionStart, 0);
    EXPECT_EQ(getPublished().selectionEnd, 3);
    EXPECT_EQ(getPublished().revision, revision);
}

// The field tells the place of its caret as the editing starts and every place after it, once each, in bytes of the text, whether the native field of the platform, a key or the app moved it, and a secret tells its offsets alone.
TEST_F(TextFieldTest, TellsWhereItsSelectionLies) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "textField", "id": "name", "value": "Ána"}, {"kind": "secretField", "id": "word", "value": "çé"}]})");
    gui->listen("name", Component::Notice::SelectionChange, true);
    gui->listen("word", Component::Notice::SelectionChange, true);
    fixture.frames(2);
    EXPECT_TRUE(events.empty());

    focus(*gui, "name");
    EXPECT_EQ(events, std::vector<std::string>{R"(name:selectionChange {"anchor":0,"carets":1,"from":0,"head":4,"to":4})"});

    events.clear();
    edit("Ána", 1, 2);
    fixture.frames(3);
    EXPECT_EQ(events, std::vector<std::string>{R"(name:selectionChange {"anchor":2,"carets":1,"from":2,"head":3,"to":3})"});

    events.clear();
    focus(*gui, "word");
    EXPECT_EQ(events, std::vector<std::string>{R"(word:selectionChange {"anchor":0,"carets":1,"from":0,"head":4,"to":4})"});
}

TEST_F(TextFieldTest, WaitsForTheInputMethodToCommit) {
    auto gui = mount(R"({"kind": "textField", "id": "name", "maxLength": 3})");
    focus(*gui, "name");
    const std::size_t published = getInput().getPublished().size();
    const ItemStack::Id field = static_cast<ItemStack::Id>(getPublished().id);
    const TextSession& session = getUi().getBackend().getTextSession();

    edit("かな", 2, 2, 0, 2);
    EXPECT_EQ(session.getComposition(field), (std::pair{0, 2}));
    EXPECT_EQ(getInput().getPublished().size(), published) << "Nothing reaches the platform while it composes.";

    edit("仮名", 2, 2);
    EXPECT_FALSE(session.getComposition(field));
    EXPECT_EQ(getPublished().text, "仮名");

    // The limit cuts what the platform typed, which the UI then pushes back as a change of its own.
    const std::uint64_t revision = getPublished().revision;
    edit("仮名です", 4, 4);
    EXPECT_EQ(getPublished().text, "仮名で");
    EXPECT_GT(getPublished().revision, revision);
    EXPECT_EQ(getPublished().selectionEnd, 3);
}

// A text of the app past the limit is cut, and the app hears what the field kept.
TEST_F(TextFieldTest, TellsTheTextOfTheAppThatTheLimitCuts) {
    auto gui = mount(R"({"kind": "textField", "id": "name", "value": "Fernando", "maxLength": 4})");
    fixture.frames(2);
    EXPECT_EQ(gui->getProperties("name")->at("value"), "Fern");
    EXPECT_EQ(getLastEvent(), R"(name:change {"value":"Fern"})");
}

// A field that names the characters it takes leaves out the others that the platform typed, pushes its text back to the native field and tells what it refused, while a value of the app loses them in silence.
TEST_F(TextFieldTest, RefusesTheCharactersThatItDoesNotTake) {
    auto gui = mount(R"({"kind": "textField", "id": "code", "value": "a7-1", "allowedCharacters": "0-9"})");
    fixture.frames(2);
    EXPECT_EQ(events, std::vector<std::string>{R"(code:change {"value":"71"})"});
    focus(*gui, "code");
    events.clear();

    const std::uint64_t revision = getPublished().revision;
    edit("71x", 3, 3);
    EXPECT_EQ(events, std::vector<std::string>{R"(code:refuse {"text":"x"})"});
    EXPECT_EQ(getPublished().text, "71");
    EXPECT_GT(getPublished().revision, revision);

    events.clear();
    edit("712", 3, 3);
    EXPECT_EQ(events, std::vector<std::string>{R"(code:change {"value":"712"})"});
    EXPECT_THROW(mount(R"({"kind": "textField", "allowedCharacters": "9-0"})"), std::invalid_argument);
}

// Keys held in play, with fields on screen that nobody edits, never turn on the text input of the platform, so no input method, such as the accent menu of macOS, opens for them.
TEST_F(TextFieldTest, LeavesTheTextInputOfThePlatformOffInPlay) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "jump", "text": "Jump"}, {"kind": "textField", "id": "name"}]})");

    for (int repeat = 0; repeat < 30; ++repeat) {
        getEngine().handleEvent({.type = platform::Event::Type::KeyDown, .key = input::Key::A, .repeat = repeat > 0});
        fixture.frames(1);
    }

    getEngine().handleEvent({.type = platform::Event::Type::KeyUp, .key = input::Key::A});
    fixture.frames(1);
    EXPECT_FALSE(getInput().isEditing());
    EXPECT_TRUE(getInput().getPublished().empty());
    EXPECT_FALSE(fixture.device().isKeyboardVisible());
}

// A platform that reports the repeats of a held key, as Windows and Linux do, deletes once for every repeat, also when several repeats arrive in one frame of a slow app, and the UI makes no repeats of its own.
TEST_F(TextFieldTest, DeletesOnceForEveryRepeatThatTheSystemReports) {
    fixture.device().setNativeTextInput(false);
    auto gui = mount(R"({"kind": "textField", "id": "name", "value": "abcdefgh"})");
    focus(*gui, "name");
    press(input::Key::End, 0);
    events.clear();

    getEngine().handleEvent({.type = platform::Event::Type::KeyDown, .key = input::Key::Backspace});
    for (int repeat = 0; repeat < 3; ++repeat) {
        getEngine().handleEvent({.type = platform::Event::Type::KeyDown, .key = input::Key::Backspace, .repeat = true});
    }

    // The field edits in the frame that the keys reach, and reports the change at the next one.
    fixture.frames(2);
    EXPECT_EQ(getLastEvent(), R"(name:change {"value":"abcd"})");

    // A key that stays down for a second without a repeat of the system deletes nothing more.
    fixture.frames(60);
    getEngine().handleEvent({.type = platform::Event::Type::KeyUp, .key = input::Key::Backspace});
    fixture.frames(1);
    EXPECT_EQ(getLastEvent(), R"(name:change {"value":"abcd"})");
    EXPECT_EQ(events.size(), 1U);
}

TEST_F(TextFieldTest, LeavesTypingToTheNativeField) {
    auto gui = mount(R"({"kind": "textField", "id": "name", "value": "abc"})");
    focus(*gui, "name");
    events.clear();

    send({.type = platform::Event::Type::Character, .character = U'x'});
    send({.type = platform::Event::Type::KeyDown, .key = input::Key::Backspace});
    send({.type = platform::Event::Type::KeyUp, .key = input::Key::Backspace});
    EXPECT_TRUE(events.empty());
    EXPECT_EQ(getPublished().text, "abc");
}

// A platform with a native field may send the keys and the characters of a keystroke next to the edit of the field, and the field types each keystroke once.
TEST_F(TextFieldTest, TypesEachKeystrokeOnceNextToItsKeys) {
    auto gui = mount(R"({"kind": "textField", "id": "name"})");
    focus(*gui, "name");
    events.clear();

    press(input::Key::O, U'o');
    edit("o", 1, 1);
    press(input::Key::I, U'i');
    edit("oi", 2, 2);
    EXPECT_EQ(events, (std::vector<std::string>{R"(name:change {"value":"o"})", R"(name:change {"value":"oi"})"}));
    EXPECT_EQ(getPublished().text, "oi");
}

// Suggestions and compositions of the native field, taken or refused, and the Backspace right after them all reach the field, which keeps taking every edit after them.
TEST_F(TextFieldTest, KeepsTypingAfterSuggestionsAndCompositions) {
    auto gui = mount(R"({"kind": "textField", "id": "name"})");
    focus(*gui, "name");
    const std::uint64_t revision = getPublished().revision;
    const ItemStack::Id field = static_cast<ItemStack::Id>(getPublished().id);
    const TextSession& session = getUi().getBackend().getTextSession();
    // clang-format off
    const auto expectText = [&](const std::string& text) {
        fixture.frames(1);
        EXPECT_EQ(getPublished().text, text);
        EXPECT_EQ(getPublished().revision, revision) << "No edit of the platform is a change of the UI.";
    };
    // clang-format on

    // A suggestion shown after the caret composes until the user takes or refuses it, and Backspace refuses it.
    edit("he", 2, 2);
    edit("hello", 2, 2, 2, 5);
    EXPECT_EQ(session.getComposition(field), (std::pair{2, 5}));
    edit("h", 1, 1);
    EXPECT_FALSE(session.getComposition(field));
    expectText("h");
    edit("hi", 2, 2);
    expectText("hi");

    // A correction that replaces a word, and the Backspace right after it.
    edit("hi tehre", 8, 8);
    edit("hi there ", 9, 9);
    expectText("hi there ");
    edit("hi there", 8, 8);
    expectText("hi there");

    // A composition of an input method that commits, and the Backspace right after it.
    edit("hi thereか", 9, 9, 8, 9);
    edit("hi there家", 9, 9);
    expectText("hi there家");
    edit("hi there", 8, 8);
    expectText("hi there");
    edit("hi there!", 9, 9);
    expectText("hi there!");
}

// Where the UI edits the text itself, Space and Enter type into the field even though they also press the focused control.
TEST_F(TextFieldTest, TypesTheKeysThatPressControls) {
    fixture.device().setNativeTextInput(false);
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "textField", "id": "name"}, {"kind": "textArea", "id": "notes"}]})");

    focus(*gui, "name");
    events.clear();
    press(input::Key::A, U'a');
    press(input::Key::Space, U' ');
    press(input::Key::B, U'b');
    ASSERT_FALSE(events.empty());
    EXPECT_EQ(getLastEvent(), R"(name:change {"value":"a b"})");
    press(input::Key::Enter, U'\r');
    EXPECT_EQ(getLastEvent(), R"(name:submit {"value":"a b"})");

    focus(*gui, "notes");
    events.clear();
    press(input::Key::A, U'a');
    press(input::Key::Enter, U'\r');
    press(input::Key::B, U'b');
    ASSERT_FALSE(events.empty());
    EXPECT_EQ(getLastEvent(), R"(notes:change {"value":"a\nb"})");
}

// Where the UI edits the text itself, the shortcuts of copying and pasting go through the clipboard of the system.
TEST_F(TextFieldTest, CopiesAndPastesThroughTheClipboardOfTheSystem) {
    fixture.device().setNativeTextInput(false);
    auto gui = mount(R"({"kind": "textField", "id": "name", "value": "Copy me"})");
    focus(*gui, "name");
    const bool mac = getUi().getBackend().getSystem().getInfo().os == platform::SystemInfo::Os::MacOs;
    const input::KeyModifiers shortcut = mac ? input::KeyModifiers{.super = true} : input::KeyModifiers{.control = true};

    press(input::Key::A, 0, shortcut);
    press(input::Key::C, 0, shortcut);
    EXPECT_EQ(fixture.device().getClipboard(), "Copy me");

    fixture.device().writeClipboard("Pasted", [](platform::SystemAnswer) {});
    events.clear();
    press(input::Key::V, 0, shortcut);
    ASSERT_FALSE(events.empty());
    EXPECT_EQ(getLastEvent(), R"(name:change {"value":"Pasted"})");
}

// Where the UI edits the text itself, the shortcuts of cutting, undoing, redoing and moving by words work as each system has them.
TEST_F(TextFieldTest, CutsUndoesRedoesAndMovesByWordsThroughTheShortcuts) {
    fixture.device().setNativeTextInput(false);
    auto gui = mount(R"({"kind": "textField", "id": "name", "value": "Red fox"})");
    focus(*gui, "name");
    const bool mac = getUi().getBackend().getSystem().getInfo().os == platform::SystemInfo::Os::MacOs;
    const input::KeyModifiers shortcut = mac ? input::KeyModifiers{.super = true} : input::KeyModifiers{.control = true};
    const input::KeyModifiers word = mac ? input::KeyModifiers{.alt = true} : input::KeyModifiers{.control = true};

    press(input::Key::End, 0);
    press(input::Key::Left, 0, word);
    EXPECT_EQ(getPublished().selectionStart, 4);
    press(input::Key::End, 0, {.shift = true});
    press(input::Key::X, 0, shortcut);
    EXPECT_EQ(fixture.device().getClipboard(), "fox");
    EXPECT_EQ(getPublished().text, "Red ");

    press(input::Key::Z, 0, shortcut);
    EXPECT_EQ(getPublished().text, "Red fox");
    press(input::Key::Z, 0, {.shift = true, .control = shortcut.control, .super = shortcut.super});
    EXPECT_EQ(getPublished().text, "Red ");
}

// A shift press selects from the caret where it stands, also after typing moved it.
TEST_F(TextFieldTest, SelectsFromTheCaretAfterTyping) {
    fixture.device().setNativeTextInput(false);
    auto gui = mount(R"({"kind": "textField", "id": "name"})");
    focus(*gui, "name");
    press(input::Key::A, U'a');
    press(input::Key::B, U'b');
    press(input::Key::C, U'c');
    press(input::Key::Left, 0, {.shift = true});
    EXPECT_EQ(getPublished().text, "abc");
    EXPECT_EQ(getPublished().selectionStart, 2);
    EXPECT_EQ(getPublished().selectionEnd, 3);
}

// A quick click with Shift selects from the caret up to it, also where the key goes up in the frame of the press.
TEST_F(TextFieldTest, SelectsUpToAShiftClickWhoseKeyGoesUpInTheSameFrame) {
    fixture.device().setNativeTextInput(false);
    auto gui = mount(R"({"kind": "textField", "id": "name", "value": "Red fox"})");
    const std::vector<TextInput::Field> fields = getInput().getVisibleFields();
    ASSERT_EQ(fields.size(), 1U);
    focus(*gui, "name");
    press(input::Key::Home, 0);
    const math::Vec2 end{fields[0].bounds.getRight() - 4.0F, fields[0].bounds.getCenter().y};
    send({.type = platform::Event::Type::MouseMove, .position = end});

    getEngine().handleEvent({.type = platform::Event::Type::KeyDown, .key = input::Key::LeftShift, .modifiers = {.shift = true}});
    getEngine().handleEvent({.type = platform::Event::Type::MouseDown, .modifiers = {.shift = true}, .position = end});
    getEngine().handleEvent({.type = platform::Event::Type::KeyUp, .key = input::Key::LeftShift});
    getEngine().handleEvent({.type = platform::Event::Type::MouseUp, .position = end});
    fixture.frames(3);
    EXPECT_EQ(getPublished().selectionStart, 0);
    EXPECT_EQ(getPublished().selectionEnd, 7);
}

TEST_F(TextFieldTest, TurnsActionsIntoSubmitNextPreviousCancelAndDismiss) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "textField", "id": "first", "value": "a"},
        {"kind": "textField", "id": "second", "returnKey": "next"},
        {"kind": "textField", "id": "third"}
    ]})");
    // clang-format on
    const std::vector<TextInput::Field> fields = getInput().getVisibleFields();
    ASSERT_EQ(fields.size(), 3U);

    focus(*gui, "first");
    act(TextInput::Action::Submit);
    ASSERT_FALSE(events.empty());
    EXPECT_EQ(getLastEvent(), R"(first:submit {"value":"a"})");
    EXPECT_FALSE(getInput().isEditing());

    focus(*gui, "first");
    act(TextInput::Action::Next);
    EXPECT_EQ(getPublished().id, fields[1].id);
    act(TextInput::Action::Previous);
    EXPECT_EQ(getPublished().id, fields[0].id);
    act(TextInput::Action::Next);
    EXPECT_EQ(getPublished().id, fields[1].id);

    // A return key labelled `next` moves on like tab.
    events.clear();
    act(TextInput::Action::Submit);
    EXPECT_EQ(getPublished().id, fields[2].id);
    EXPECT_TRUE(events.empty());

    // Cancel reverts what the field took since it was focused.
    edit("typo", 4, 4);
    act(TextInput::Action::Cancel);
    EXPECT_FALSE(getInput().isEditing());
    EXPECT_EQ(getLastEvent(), R"(third:change {"value":""})");

    focus(*gui, "first");
    events.clear();
    act(TextInput::Action::Dismissed);
    EXPECT_FALSE(getInput().isEditing());
    EXPECT_TRUE(events.empty());
}

// A machine that draws few frames a second hands the UI several keys at once, and what follows tab or a return key labelled `next` belongs to the field that they lead to.
TEST_F(TextFieldTest, TypesWhatFollowsTabAndNextWithinOneFrameIntoTheNextField) {
    fixture.device().setNativeTextInput(false);
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "textField", "id": "first"},
        {"kind": "textField", "id": "second", "returnKey": "next"},
        {"kind": "textField", "id": "third"}
    ]})");
    const auto type = [this](input::Key key, char32_t character) {
        getEngine().handleEvent({.type = platform::Event::Type::KeyDown, .key = key});
        if (character != 0) {
            getEngine().handleEvent({.type = platform::Event::Type::Character, .character = character});
        }

        getEngine().handleEvent({.type = platform::Event::Type::KeyUp, .key = key});
    };
    // clang-format on
    focus(*gui, "first");
    events.clear();

    type(input::Key::A, U'a');
    type(input::Key::Tab, 0);
    type(input::Key::B, U'b');
    type(input::Key::C, U'c');
    type(input::Key::Enter, 0);
    type(input::Key::D, U'd');
    fixture.frames(4);
    EXPECT_EQ(events, (std::vector<std::string>{R"(first:change {"value":"a"})", R"(second:change {"value":"bc"})", R"(third:change {"value":"d"})"}));
}

// A native field goes on with the text of the field that tab left until it hears of the next one, whose letters it types meanwhile, while a correction of the text that it left stays out of the next field.
TEST_F(TextFieldTest, TypesWhatTheNativeFieldAddsAfterTabIntoTheNextField) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "textField", "id": "first"}, {"kind": "textField", "id": "second"}]})");
    focus(*gui, "first");
    edit("a", 1, 1);
    events.clear();

    const TextInput::Field first = getPublished();
    // clang-format off
    const auto add = [this, &first](std::string text) {
        const int end = static_cast<int>(text.size());
        getEngine().handleEvent({.type = platform::Event::Type::TextEdited, .textEdit = {.field = first.id, .revision = first.revision, .text = std::move(text), .selectionStart = end, .selectionEnd = end}});
    };
    // clang-format on
    getEngine().handleEvent({.type = platform::Event::Type::TextAction, .textEdit = {.field = first.id}, .textAction = TextInput::Action::Next});
    add("ab");
    fixture.frames(3);
    EXPECT_EQ(events, (std::vector<std::string>{R"(second:change {"value":"b"})"}));

    add("abc");
    fixture.frames(1);
    add("Abc");
    fixture.frames(1);
    EXPECT_EQ(events, (std::vector<std::string>{R"(second:change {"value":"b"})", R"(second:change {"value":"bc"})"}));
    EXPECT_NE(getPublished().id, first.id);
    EXPECT_EQ(getPublished().text, "bc");
}

// A field that a key, a gamepad or the app opens shows its text selected, while the fields of a TV open with the caret after their text, since the keyboard of the system there may show no selection.
TEST_F(TextFieldTest, OpensAtTheEndOfItsTextWhereTheFieldsOfTheSystemDo) {
    struct Case {
        std::string_view description;
        bool openedAtEnd;
        int selectionStart;
    };
    constexpr std::array kCases{Case{"a computer", false, 0}, Case{"a TV", true, 4}};
    for (const Case& entry : kCases) {
        SCOPED_TRACE(entry.description);
        getInput().setOpenedAtEnd(entry.openedAtEnd);
        auto gui = mount(R"({"kind": "textField", "id": "city", "value": "Ilha"})");
        focus(*gui, "city");
        EXPECT_EQ(getPublished().text, "Ilha");
        EXPECT_EQ(getPublished().selectionStart, entry.selectionStart);
        EXPECT_EQ(getPublished().selectionEnd, 4);
        getUi().unmount(*gui);
        fixture.frames(1);
    }
}

// A field that edits with its text selected draws the same frames as it does unfocused, without allocating.
TEST_F(TextFieldTest, DrawsAFieldWithASelectionWithoutAllocating) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "textField", "id": "name", "value": "A long name that a person typed into the field", "width": 900}]})");
    // clang-format off
    const auto measure = [this] {
        fixture.frames(5);
        const test::AllocationTracker tracker;
        fixture.frames(10);
        return tracker.getTotal();
    };
    // clang-format on
    const std::size_t unfocused = measure();

    focus(*gui, "name");
    ASSERT_TRUE(getInput().isEditing());
    ASSERT_NE(getPublished().selectionStart, getPublished().selectionEnd);
    EXPECT_EQ(measure(), unfocused);
}

// The focus that a GUI asks for holds only while the person chooses no other control, so a click on another field before the focus arrives, in the frame the GUI asks for it or in the frame the focus lands, keeps the editing in the field the person clicked.
TEST_F(TextFieldTest, KeepsTheFieldThatAClickChoseBeforeTheFocusThatTheGuiAskedFor) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "textField", "id": "name"}, {"kind": "textField", "id": "crew"}]})");
    const std::vector<TextInput::Field> fields = getInput().getVisibleFields();
    ASSERT_EQ(fields.size(), 2U);
    const math::Vec2 crew = fields[1].bounds.getCenter();
    send({.type = platform::Event::Type::MouseMove, .position = crew});

    for (int framesBeforeClick = 0; framesBeforeClick < 2; ++framesBeforeClick) {
        getUi().getContext().getItems().clearActive();
        fixture.frames(2);
        ASSERT_FALSE(getInput().isEditing());

        gui->command(getUi().getContext(), "name", "focus", core::Json::object());
        fixture.frames(framesBeforeClick);
        getEngine().handleEvent({.type = platform::Event::Type::MouseDown, .position = crew});
        getEngine().handleEvent({.type = platform::Event::Type::MouseUp, .position = crew});
        fixture.frames(6);
        ASSERT_TRUE(getInput().isEditing());
        EXPECT_EQ(getPublished().id, fields[1].id) << "The focus that the GUI asked for took the clicked field, with " << framesBeforeClick << " frames between the request and the click.";
    }
}

// A screen that turns lays the GUI out again around the field being edited, which keeps its text, its focus and the keyboard.
TEST_F(TextFieldTest, KeepsEditingWhenTheScreenTurns) {
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "label", "text": "Name"}, {"kind": "textField", "id": "name", "align": "stretch"}]})");
    focus(*gui, "name");
    edit("Ada", 3, 3);
    const math::Rect2D wide = getPublished().bounds;

    // The field edits in every frame of the turn, so the keyboard never closes.
    fixture.device().resize({1080.0F, 1920.0F});

    for (int frame = 0; frame < 3; ++frame) {
        fixture.frames(1);
        EXPECT_TRUE(getInput().isEditing());
    }

    EXPECT_EQ(getPublished().text, "Ada");
    EXPECT_NE(getPublished().bounds, wide) << "The native field follows the field to its new place.";
    edit("Ada L", 5, 5);
    EXPECT_EQ(getPublished().text, "Ada L");
}

// The caret of a focused empty field stands before its placeholder with a caret width of room between them, so it never touches the first letter.
TEST_F(TextFieldTest, KeepsTheCaretOfAnEmptyFieldClearOfItsPlaceholder) {
    auto gui = mount(R"({"kind": "column", "style": {"colors": {"caret": "#FFFF0000"}}, "children": [{"kind": "textField", "id": "name", "placeholder": "Island name"}]})");
    focus(*gui, "name");
    const DrawListPlayer::Drawn drawn = test::UiFixture::inspect(getUi());
    const std::vector<graphics2d::Shape2D>& shapes = drawn.shapes;
    const auto caret = std::ranges::find_if(shapes, [](const graphics2d::Shape2D& shape) { return shape.color == math::Color::fromHex(0xFFFF0000U); });
    const std::vector<DrawListPlayer::DrawnText>& texts = drawn.texts;
    const auto placeholder = std::ranges::find_if(texts, [](const DrawListPlayer::DrawnText& text) { return text.content == "Island name"; });
    ASSERT_NE(caret, shapes.end());
    ASSERT_NE(placeholder, texts.end());
    EXPECT_FLOAT_EQ(placeholder->origin.x - caret->bounds.getRight(), getUi().getTheme().getMetric(Theme::Metric::CaretWidth));
}

// A mouse that drags across a field selects by the text the field draws, also in a field whose text stands in its middle, so the selection runs from where the press landed to where the mouse is.
TEST_F(TextFieldTest, SelectsTheTextThatAMouseDragsAcross) {
    fixture.device().setNativeTextInput(false);
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "numberField", "id": "count", "value": 12345, "max": 100000, "width": 600}]})");
    const std::vector<TextInput::Field> fields = getInput().getVisibleFields();
    ASSERT_EQ(fields.size(), 1U);
    const math::Rect2D field = fields[0].bounds;
    const math::Vec2 middle = field.getCenter();
    const math::Vec2 end{field.getRight() - 4.0F, middle.y};
    send({.type = platform::Event::Type::MouseMove, .position = middle});
    send({.type = platform::Event::Type::MouseDown, .position = middle});

    for (int step = 1; step <= 10; ++step) {
        const float share = static_cast<float>(step) / 10.0F;
        send({.type = platform::Event::Type::MouseMove, .position = middle + (end - middle) * share});
    }

    send({.type = platform::Event::Type::MouseUp, .position = end});
    ASSERT_TRUE(getInput().isEditing());
    const int start = std::min(getPublished().selectionStart, getPublished().selectionEnd);
    const int finish = std::max(getPublished().selectionStart, getPublished().selectionEnd);
    EXPECT_GT(start, 0) << "The selection starts where the press landed, inside the digits in the middle of the field.";
    EXPECT_LT(start, 5);
    EXPECT_EQ(finish, 5) << "The selection runs to the end of the digits under the mouse.";
}

// The return keys walk a form as the keyboards of phones do: `next` moves the editing to the next field of the form, and `go` sends the form and ends the editing, while the fields keep what the person typed.
TEST_F(TextFieldTest, WalksAFormWithItsReturnKeysAndSendsIt) {
    // clang-format off
    auto gui = mount(R"({"kind": "form", "id": "signIn", "children": [
        {"kind": "textField", "id": "email", "keyboard": "email", "returnKey": "next"},
        {"kind": "secretField", "id": "password", "returnKey": "go"}
    ]})");
    // clang-format on
    focus(*gui, "email");
    edit("ilha@haylen.dev", 15, 15);
    act(TextInput::Action::Submit);
    fixture.frames(2);
    const TextInput::Field password = getPublished();
    EXPECT_EQ(password.options.keyboard, TextInput::Keyboard::Password);

    edit("mar", 3, 3);
    events.clear();
    act(TextInput::Action::Submit);
    EXPECT_FALSE(getInput().isEditing());
    EXPECT_TRUE(std::ranges::any_of(events, [](const std::string& event) { return event.starts_with("signIn:submit"); }));
    EXPECT_EQ(getInput().getVisibleFields()[0].text, "ilha@haylen.dev");
    EXPECT_EQ(getInput().getVisibleFields()[1].text, "mar");
}

} // namespace haylen::ui
