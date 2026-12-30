#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/graphics/DrawList2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/MouseButton.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/NodeEvent.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "haylen/ui/paint/PaintLayer.hpp"
#include "runtime/headless/Device.hpp"
#include "support/LuaFixture.hpp"
#include "support/LuaUiFixture.hpp"
#include "support/RecordedEvent.hpp"
#include "ui/ScrollArbiter.hpp"
#include "ui/editing/TextSession.hpp"

namespace haylen::lua::ui {

// Drives text fields as a native field of the platform would, through the recording text input of the headless platform.
class TextInputTest : public ::testing::Test {
  protected:
    using TextInput = haylen::platform::TextInput;

    TextInputTest() {
        fixture.device().setNativeTextInput(true);
        // clang-format off
        connection = getUi().events.connect([this](haylen::ui::Gui&, const haylen::ui::NodeEvent& event) {
            const haylen::test::RecordedEvent recorded = haylen::test::RecordedEvent::record(event);
            if (recorded.name != "focus" && recorded.name != "blur") {
                events.push_back(recorded.id + ":" + recorded.name + " " + recorded.value.dump());
            }
        });
        // clang-format on
    }

    haylen::core::Engine& getEngine() {
        return fixture.engine();
    }
    haylen::ui::Ui& getUi() {
        return getEngine().getService<haylen::ui::Ui>();
    }
    haylen::platform::headless::TextInput& getInput() {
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

    void touch(haylen::platform::Event::Type type, haylen::math::Vec2 point) {
        haylen::platform::Event event;
        event.type = type;
        event.touchCount = 1;
        event.touches[0] = {.id = 1, .position = getEngine().getService<haylen::graphics::Viewport>().toFramebuffer(point + getEngine().getService<haylen::graphics::Viewport>().getVisibleRect().getMin()), .changed = true};
        getEngine().handleEvent(event);
    }

    std::shared_ptr<haylen::ui::Gui> mount(const std::string& json) {
        auto gui = getUi().createGui(haylen::core::Json::parse(json), haylen::ui::Placement::Screen);
        getUi().mount(gui);
        fixture.frames(1);
        return gui;
    }

    void focus(haylen::ui::Gui& gui, const std::string& id) {
        gui.command(getUi().getContext(), id, "focus", haylen::core::Json::object());
        fixture.frames(2);
    }

    void send(haylen::platform::Event event) {
        getEngine().handleEvent(event);
        fixture.frames(2);
    }

    void edit(std::string text, int selectionStart, int selectionEnd, int compositionStart = -1, int compositionEnd = -1) {
        const TextInput::Field& field = getPublished();
        send({.type = haylen::platform::Event::Type::TextEdited, .textEdit = {.field = field.id, .revision = field.revision, .text = std::move(text), .selectionStart = selectionStart, .selectionEnd = selectionEnd, .compositionStart = compositionStart, .compositionEnd = compositionEnd}});
    }

    void act(TextInput::Action action) {
        send({.type = haylen::platform::Event::Type::TextAction, .textEdit = {.field = getPublished().id}, .textAction = action});
    }

    // Presses a key the way a physical keyboard does, with the character it types in the same frame as the key.
    void press(haylen::input::Key key, char32_t character, haylen::input::KeyModifiers modifiers = {}) {
        getEngine().handleEvent({.type = haylen::platform::Event::Type::KeyDown, .key = key, .modifiers = modifiers});

        if (character != 0) {
            getEngine().handleEvent({.type = haylen::platform::Event::Type::Character, .modifiers = modifiers, .character = character});
        }

        fixture.frames(1);
        getEngine().handleEvent({.type = haylen::platform::Event::Type::KeyUp, .key = key, .modifiers = modifiers});
        fixture.frames(1);
    }

    // Returns the element of the last accessibility tree whose label is the text, such as a command of the edit menu of the UI, which throws when there is none.
    haylen::platform::AccessibilityElement findElement(std::string_view label) {
        const std::vector<haylen::platform::headless::Device::AccessibilityTree>& trees = fixture.device().getAccessibilityTrees();
        if (trees.empty()) {
            throw std::runtime_error("The platform received no accessibility tree.");
        }

        const auto found = std::ranges::find(trees.back().elements, label, &haylen::platform::AccessibilityElement::label);
        if (found == trees.back().elements.end()) {
            throw std::runtime_error("The last accessibility tree has no element \"" + std::string(label) + "\".");
        }

        return *found;
    }

    // Clicks a button of the mouse at a point in framebuffer pixels, where the elements of the accessibility tree lie.
    void click(haylen::math::Vec2 point, haylen::input::MouseButton button = haylen::input::MouseButton::Left) {
        send({.type = haylen::platform::Event::Type::MouseMove, .position = point});
        send({.type = haylen::platform::Event::Type::MouseDown, .mouseButton = button, .position = point});
        send({.type = haylen::platform::Event::Type::MouseUp, .mouseButton = button, .position = point});
    }

    // Returns the place of a point of the UI in framebuffer pixels, where the events of the mouse lie.
    haylen::math::Vec2 toFramebuffer(haylen::math::Vec2 point) {
        return getEngine().getService<haylen::graphics::Viewport>().toFramebuffer(point + getEngine().getService<haylen::graphics::Viewport>().getVisibleRect().getMin());
    }

    test::LuaFixture fixture;
    std::vector<std::string> events;
    haylen::core::Connection connection;
};

TEST_F(TextInputTest, PublishesTheFocusedFieldWithItsKeyboard) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "textField", "id": "email", "value": "ana", "keyboard": "email", "returnKey": "go", "autocorrect": true, "autocapitalize": "words", "maxLength": 40},
        {"kind": "textArea", "id": "notes"},
        {"kind": "secretField", "id": "pin"},
        {"kind": "numberField", "id": "count", "min": -5, "max": 5}
    ]})");
    // clang-format on

    // Every field on screen is offered to the platform with its keyboard, and the defaults follow the keyboard.
    const std::vector<TextInput::Field>& visible = getInput().getVisibleFields();
    ASSERT_EQ(visible.size(), 4U);
    EXPECT_EQ(visible[0].bounds, test::LuaUiFixture::getComponent(*gui, "email").getBounds());
    EXPECT_EQ(visible[0].options, (TextInput::Options{.keyboard = TextInput::Keyboard::Email, .returnKey = TextInput::ReturnKey::Go, .capitalization = TextInput::Capitalization::Words, .autocorrect = true, .maxLength = 40}));
    EXPECT_EQ(visible[1].options, (TextInput::Options{.keyboard = TextInput::Keyboard::Multiline, .rowMoves = true}));
    EXPECT_EQ(visible[2].options, (TextInput::Options{.keyboard = TextInput::Keyboard::Password, .capitalization = TextInput::Capitalization::None, .autocorrect = false}));
    EXPECT_EQ(visible[3].options.keyboard, TextInput::Keyboard::Text) << "Numeric keypads have no minus sign.";
    EXPECT_FLOAT_EQ(getInput().getTapSlop(), getUi().getBackend().getScrollArbiter().getDragSlop()) << "A press taps a field within the slop of a drag, in framebuffer pixels.";
    EXPECT_TRUE(getInput().getPublished().empty());

    focus(*gui, "email");
    ASSERT_TRUE(getInput().isEditing());
    const TextInput::Field& field = getPublished();
    EXPECT_EQ(field.id, visible[0].id);
    EXPECT_EQ(field.text, "ana");
    EXPECT_EQ(field.selectionStart, 0) << "A field focused from the keyboard selects its text.";
    EXPECT_EQ(field.selectionEnd, 3);
    EXPECT_EQ(field.bounds, visible[0].bounds);
    EXPECT_FALSE(field.caret.isEmpty());
    EXPECT_TRUE(field.bounds.contains(field.caret.getCenter()));
    EXPECT_FALSE(fixture.device().isKeyboardVisible()) << "Fields of the UI never open the plain keyboard.";

    getUi().getContext().getItems().clearActive();
    fixture.frames(1);
    EXPECT_FALSE(getInput().isEditing());
}

// The press of accept that opens a field ends before the platform edits it, so its release never types into the keyboard of the system, as the remote of the Apple TV would type the key under the focus.
TEST_F(TextInputTest, OpensTheNativeFieldOnceThePressOfAcceptEnds) {
    mount(R"({"kind": "column", "children": [{"kind": "button", "id": "go", "text": "Go", "autofocus": true}, {"kind": "textField", "id": "name"}]})");
    // The first key shows the focus, and the next one moves it to the field.
    for (int press = 0; press < 2; ++press) {
        send({.type = haylen::platform::Event::Type::KeyDown, .key = haylen::input::Key::Down});
        send({.type = haylen::platform::Event::Type::KeyUp, .key = haylen::input::Key::Down});
    }

    ASSERT_EQ(fixture.lua("return require('haylen.ui').focused().id"), "name");
    ASSERT_FALSE(getInput().isEditing());

    send({.type = haylen::platform::Event::Type::KeyDown, .key = haylen::input::Key::Enter});
    fixture.frames(30);
    ASSERT_NE(getUi().getContext().getBackend().getTextSession().getActiveField(), 0U) << "The press opens the field.";
    EXPECT_FALSE(getInput().isEditing());
    EXPECT_TRUE(getInput().getPublished().empty());
    send({.type = haylen::platform::Event::Type::KeyUp, .key = haylen::input::Key::Enter});
    ASSERT_TRUE(getInput().isEditing());
    ASSERT_FALSE(getInput().getVisibleFields().empty());
    EXPECT_EQ(getPublished().id, getInput().getVisibleFields().front().id);
}

// A field of the UI takes the native input from the plain keyboard of the app and gives it back when it finishes, and closing the plain keyboard meanwhile leaves the field editing.
TEST_F(TextInputTest, SharesTheNativeInputWithThePlainKeyboardOfTheApp) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "textField", "id": "name", "value": "Ana"}, {"kind": "textField", "id": "town"}]})");
    fixture.runLua("window = require('haylen.window') window.setKeyboardVisible(true)");
    ASSERT_TRUE(fixture.device().isKeyboardVisible());

    focus(*gui, "name");
    EXPECT_NE(getPublished().id, TextInput::kKeyboardField);
    act(TextInput::Action::Submit);
    EXPECT_TRUE(fixture.device().isKeyboardVisible()) << "A field that the player submits leaves the keyboard of the app open.";

    focus(*gui, "town");
    fixture.runLua("window.setKeyboardVisible(false)");
    EXPECT_TRUE(getInput().isEditing());
    EXPECT_NE(getPublished().id, TextInput::kKeyboardField) << "The field keeps editing while the app closes its keyboard.";
    act(TextInput::Action::Submit);
    EXPECT_FALSE(getInput().isEditing());
}

// The keys and the characters that the app emits type into the field while the native field of the platform edits it, which receives the new text.
TEST_F(TextInputTest, TypesTheInputThatTheAppEmitsWhileTheNativeFieldEdits) {
    auto gui = mount(R"({"kind": "textField", "id": "name"})");
    focus(*gui, "name");

    fixture.runLua("require('haylen.input').emit({{type = 'character', character = 'o'}, {type = 'character', character = 'x'}})");
    fixture.frames(2);
    fixture.runLua("require('haylen.input').emit({{type = 'keyDown', key = 'backspace'}, {type = 'keyUp', key = 'backspace'}, {type = 'character', character = 'i'}})");
    fixture.frames(3);
    EXPECT_EQ(getLastEvent(), R"(name:change {"value":"oi"})");
    EXPECT_EQ(getPublished().text, "oi");
}

TEST_F(TextInputTest, LiftsTheFocusedFieldAboveTheKeyboard) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "spacer", "height": 900}, {"kind": "textField", "id": "name"}]})");
    const haylen::math::Rect2D resting = test::LuaUiFixture::getComponent(*gui, "name").getBounds();
    focus(*gui, "name");

    send({.type = haylen::platform::Event::Type::KeyboardChanged, .keyboardFrame = {0.0F, 540.0F, 1920.0F, 540.0F}});
    fixture.frames(60);
    const haylen::math::Rect2D lifted = test::LuaUiFixture::getComponent(*gui, "name").getBounds();
    EXPECT_LE(lifted.getBottom(), 540.0F);
    EXPECT_GE(lifted.getBottom(), 500.0F);
    EXPECT_EQ(getPublished().bounds, lifted) << "The platform follows the field.";

    send({.type = haylen::platform::Event::Type::KeyboardChanged});
    fixture.frames(60);
    EXPECT_EQ(test::LuaUiFixture::getComponent(*gui, "name").getBounds(), resting);
}

// A keyboard whose top falls between two units leaves the lifted field still instead of flipping it between them frame after frame.
TEST_F(TextInputTest, HoldsTheLiftedFieldStillOverAKeyboardBetweenTwoUnits) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "spacer", "height": 900}, {"kind": "textField", "id": "name"}]})");
    focus(*gui, "name");
    send({.type = haylen::platform::Event::Type::KeyboardChanged, .keyboardFrame = {0.0F, 540.4F, 1920.0F, 539.6F}});
    fixture.frames(60);

    const haylen::math::Rect2D lifted = test::LuaUiFixture::getComponent(*gui, "name").getBounds();
    EXPECT_LE(lifted.getBottom(), 540.4F);

    for (int frame = 0; frame < 30; ++frame) {
        fixture.frames(1);
        ASSERT_EQ(test::LuaUiFixture::getComponent(*gui, "name").getBounds(), lifted) << "The field moves in frame " << frame << " after the lift settled.";
    }
}

// On a dense screen a pixel spans a fraction of a unit, and the layout places nodes on whole units and their edges on whole pixels, so a layout moved by the lift would not move the field by the lift. The lift moves what the GUIs draw instead, so a field that the keyboard covers settles at 30 frames per second wherever the top of the keyboard lies, and then holds still, as the form of a page on a phone in landscape shows it.
TEST_F(TextInputTest, HoldsTheLiftedFieldStillOnADenseScreen) {
    fixture.device().setPixelDensity(3.0F);
    fixture.device().resize({874.0F, 402.0F});
    fixture.frames(2);
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 24, "gap": 12, "children": [
        {"kind": "label", "text": "Text fields", "font": "heading"},
        {"kind": "row", "gap": 16, "children": [{"kind": "formField", "label": "Island", "help": "Return key", "grow": 1, "children": [{"kind": "textField", "id": "name"}]}, {"kind": "formField", "label": "Crew", "grow": 1, "children": [{"kind": "textField", "id": "crew"}]}]}]})");
    // clang-format on
    focus(*gui, "name");
    const haylen::math::Rect2D resting = getPublished().bounds;
    const haylen::math::Vec2 screen = getEngine().getService<haylen::graphics::Viewport>().getFramebufferSize();

    for (int step = 0; step < 20; ++step) {
        const float top = resting.y + 1.7F * static_cast<float>(step);
        send({.type = haylen::platform::Event::Type::KeyboardChanged, .keyboardFrame = {0.0F, top, screen.x, screen.y - top}});
        fixture.frames(30, 1.0 / 30.0);
        const haylen::math::Rect2D settled = test::LuaUiFixture::getComponent(*gui, "name").getBounds();
        ASSERT_LE(getPublished().bounds.getBottom(), top) << "The field stays under a keyboard whose top lies at " << top << " pixels.";
        for (int frame = 0; frame < 10; ++frame) {
            fixture.frames(1, 1.0 / 30.0);
            ASSERT_EQ(test::LuaUiFixture::getComponent(*gui, "name").getBounds(), settled) << "The field moves in frame " << frame << " over a keyboard whose top lies at " << top << " pixels.";
        }
    }
}

// A keyboard that hides while a finger presses a button next to a field leaves the UI where it was until the finger lifts, so the button it pressed takes the tap.
TEST_F(TextInputTest, KeepsTheUiInPlaceUntilAPressThatHidesTheKeyboardLifts) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "spacer", "height": 900}, {"kind": "row", "children": [{"kind": "textField", "id": "draft", "grow": 1}, {"kind": "button", "id": "send", "text": "Send"}]}]})");
    focus(*gui, "draft");
    send({.type = haylen::platform::Event::Type::KeyboardChanged, .keyboardFrame = {0.0F, 540.0F, 1920.0F, 540.0F}});
    fixture.frames(60);

    const haylen::math::Vec2 button = test::LuaUiFixture::getComponent(*gui, "send").getBounds().getCenter();
    touch(haylen::platform::Event::Type::TouchBegan, button);
    fixture.frames(2);
    send({.type = haylen::platform::Event::Type::KeyboardChanged});
    fixture.frames(20);
    EXPECT_EQ(test::LuaUiFixture::getComponent(*gui, "send").getBounds().getCenter(), button);
    touch(haylen::platform::Event::Type::TouchEnded, button);
    fixture.frames(3);
    EXPECT_NE(std::ranges::find(events, std::string("send:click {\"clicks\":1}")), events.end());
}

// The part of an area that the keyboard covers joins the end of its content while the keyboard shows, so a finger scrolls what lies under the keyboard above it, and the content goes back once the keyboard hides.
TEST_F(TextInputTest, ScrollsWhatTheKeyboardCoversAboveIt) {
    auto gui = mount(R"({"kind": "scroll", "id": "page", "width": 600, "height": 1000, "children": [{"kind": "column", "children": [{"kind": "textField", "id": "name"}, {"kind": "spacer", "height": 700}, {"kind": "button", "id": "last", "text": "Last"}]}]})");
    const haylen::math::Rect2D resting = test::LuaUiFixture::getComponent(*gui, "last").getBounds();
    ASSERT_GT(resting.getBottom(), 540.0F);
    focus(*gui, "name");
    send({.type = haylen::platform::Event::Type::KeyboardChanged, .keyboardFrame = {0.0F, 540.0F, 1920.0F, 540.0F}});
    fixture.frames(30);

    const haylen::math::Vec2 start{300.0F, 400.0F};
    touch(haylen::platform::Event::Type::TouchBegan, start);
    fixture.frames(1);
    for (int step = 1; step <= 30; ++step) {
        touch(haylen::platform::Event::Type::TouchMoved, start - haylen::math::Vec2{0.0F, 20.0F * static_cast<float>(step)});
        fixture.frames(1);
    }

    touch(haylen::platform::Event::Type::TouchEnded, start - haylen::math::Vec2{0.0F, 600.0F});
    fixture.frames(120);
    const haylen::math::Rect2D scrolled = test::LuaUiFixture::getComponent(*gui, "last").getBounds();
    EXPECT_LE(scrolled.getBottom(), 540.5F) << "The last button stays under the keyboard.";
    EXPECT_GE(scrolled.getBottom(), 539.5F) << "The content scrolls past the room that the keyboard covers.";
    EXPECT_TRUE(getInput().isEditing());

    send({.type = haylen::platform::Event::Type::KeyboardChanged});
    fixture.frames(120);
    EXPECT_EQ(test::LuaUiFixture::getComponent(*gui, "last").getBounds(), resting);
}

// A finger edits a field once it taps it, with the caret where it lifted, and a finger that only presses the field edits nothing yet.
TEST_F(TextInputTest, StartsEditingAFieldWhenAFingerTapsIt) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "textField", "id": "name", "value": "Ada Lovelace", "width": 900}]})");
    const haylen::math::Rect2D field = test::LuaUiFixture::getComponent(*gui, "name").getBounds();
    const haylen::math::Vec2 start{field.x + 30.0F, field.getCenter().y};
    touch(haylen::platform::Event::Type::TouchBegan, start);
    fixture.frames(3);
    EXPECT_FALSE(getInput().isEditing());

    touch(haylen::platform::Event::Type::TouchEnded, start);
    fixture.frames(3);
    ASSERT_TRUE(getInput().isEditing());
    EXPECT_EQ(getPublished().selectionStart, getPublished().selectionEnd);
    EXPECT_LT(getPublished().selectionStart, 4);
}

// A text area of many lines starts editing at the line a finger taps, and a later tap on another line moves the caret there while the area keeps the focus and the keyboard.
TEST_F(TextInputTest, KeepsEditingATextAreaThatAFingerTapsAgain) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "textArea", "id": "notes", "value": "One\nTwo\nThree\nFour\nFive\nSix\nSeven\nEight", "width": 900, "height": 400}]})");
    const haylen::math::Rect2D area = test::LuaUiFixture::getComponent(*gui, "notes").getBounds();
    const haylen::math::Vec2 top{area.x + 30.0F, area.y + 20.0F};
    const haylen::math::Vec2 lower{area.x + 30.0F, area.getBottom() - 40.0F};
    touch(haylen::platform::Event::Type::TouchBegan, top);
    fixture.frames(2);
    touch(haylen::platform::Event::Type::TouchEnded, top);
    fixture.frames(3);
    ASSERT_TRUE(getInput().isEditing());
    EXPECT_LT(getPublished().selectionStart, 4);

    touch(haylen::platform::Event::Type::TouchBegan, lower);
    fixture.frames(2);
    touch(haylen::platform::Event::Type::TouchEnded, lower);
    fixture.frames(3);
    EXPECT_TRUE(getInput().isEditing());
    EXPECT_GT(getPublished().selectionStart, 8);
    EXPECT_EQ(getPublished().selectionStart, getPublished().selectionEnd);
}

// A finger that swipes along a field that is not editing is no tap, so the field stays as it was.
TEST_F(TextInputTest, EditsNothingWhenAFingerSwipesAcrossAField) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "textField", "id": "name", "value": "Ada Lovelace", "width": 900}]})");
    const haylen::math::Rect2D field = test::LuaUiFixture::getComponent(*gui, "name").getBounds();
    const haylen::math::Vec2 start{field.x + 30.0F, field.getCenter().y};
    touch(haylen::platform::Event::Type::TouchBegan, start);
    fixture.frames(2);

    for (int step = 1; step <= 5; ++step) {
        touch(haylen::platform::Event::Type::TouchMoved, start + haylen::math::Vec2{20.0F * static_cast<float>(step), 0.0F});
        fixture.frames(1);
    }

    touch(haylen::platform::Event::Type::TouchEnded, start + haylen::math::Vec2{100.0F, 0.0F});
    fixture.frames(3);
    EXPECT_FALSE(getInput().isEditing());
}

// A finger that drags a list over the field being edited scrolls the list and leaves the field editing.
TEST_F(TextInputTest, ScrollsOverAFieldBeingEditedAndKeepsEditing) {
    auto gui = mount(R"({"kind": "scroll", "id": "page", "width": 600, "height": 400, "children": [{"kind": "column", "id": "content", "children": [{"kind": "textField", "id": "name"}, {"kind": "spacer", "height": 4000}]}]})");
    focus(*gui, "name");
    fixture.frames(2);
    ASSERT_TRUE(getInput().isEditing());
    const haylen::math::Vec2 field = test::LuaUiFixture::getComponent(*gui, "name").getBounds().getCenter();
    const float top = test::LuaUiFixture::getComponent(*gui, "content").getBounds().y;
    touch(haylen::platform::Event::Type::TouchBegan, field);
    fixture.frames(2);

    for (int step = 1; step <= 10; ++step) {
        touch(haylen::platform::Event::Type::TouchMoved, field - haylen::math::Vec2{0.0F, 8.0F * static_cast<float>(step)});
        fixture.frames(1);
    }

    touch(haylen::platform::Event::Type::TouchEnded, field - haylen::math::Vec2{0.0F, 80.0F});
    fixture.frames(2);
    EXPECT_LT(test::LuaUiFixture::getComponent(*gui, "content").getBounds().y, top - 40.0F);
    EXPECT_TRUE(getInput().isEditing());
}

// A finger that lands on the field being edited and travels far within one frame, as on a frame that came late, scrolls the area around the field in the frame of its press, and the field keeps editing.
TEST_F(TextInputTest, KeepsEditingWhenAFingerLandsAndTravelsInOneFrame) {
    for (const std::string_view kind : {"textField", "textArea", "textEditor"}) {
        SCOPED_TRACE(kind);
        auto gui = mount(std::format(R"({{"kind": "scroll", "id": "page", "width": 600, "height": 400, "children": [{{"kind": "column", "id": "content", "children": [{{"kind": "spacer", "height": 200}}, {{"kind": "{}", "id": "notes", "height": 60}}, {{"kind": "spacer", "height": 4000}}]}}]}})", kind));
        focus(*gui, "notes");
        fixture.frames(2);
        ASSERT_TRUE(getInput().isEditing());
        const haylen::math::Vec2 field = test::LuaUiFixture::getComponent(*gui, "notes").getBounds().getCenter();
        const float top = test::LuaUiFixture::getComponent(*gui, "content").getBounds().y;
        touch(haylen::platform::Event::Type::TouchBegan, field);
        touch(haylen::platform::Event::Type::TouchMoved, field - haylen::math::Vec2{0.0F, 90.0F});
        touch(haylen::platform::Event::Type::TouchMoved, field - haylen::math::Vec2{0.0F, 180.0F});
        fixture.frames(1);
        touch(haylen::platform::Event::Type::TouchEnded, field - haylen::math::Vec2{0.0F, 180.0F});
        fixture.frames(3);
        EXPECT_LT(test::LuaUiFixture::getComponent(*gui, "content").getBounds().y, top - 100.0F);
        EXPECT_TRUE(getInput().isEditing());
    }
}

// A finger that presses outside the field being edited and drags scrolls the form, and the field keeps editing with the keyboard, its focus and its text.
TEST_F(TextInputTest, KeepsEditingWhileAFingerScrollsTheFormFromOutsideTheField) {
    auto gui = mount(R"({"kind": "scroll", "id": "page", "width": 600, "height": 400, "children": [{"kind": "column", "id": "content", "children": [{"kind": "textField", "id": "name"}, {"kind": "button", "id": "save", "text": "Save"}, {"kind": "spacer", "height": 4000}]}]})");
    focus(*gui, "name");
    edit("Ada", 3, 3);
    ASSERT_TRUE(getInput().isEditing());
    events.clear();
    const haylen::math::Vec2 start = test::LuaUiFixture::getComponent(*gui, "save").getBounds().getCenter();
    const float top = test::LuaUiFixture::getComponent(*gui, "content").getBounds().y;
    touch(haylen::platform::Event::Type::TouchBegan, start);
    fixture.frames(2);
    EXPECT_TRUE(getInput().isEditing()) << "A press outside the field decides nothing yet.";

    for (int step = 1; step <= 10; ++step) {
        touch(haylen::platform::Event::Type::TouchMoved, start - haylen::math::Vec2{0.0F, 8.0F * static_cast<float>(step)});
        fixture.frames(1);
        ASSERT_TRUE(getInput().isEditing()) << "The field stops editing at step " << step << " of the drag.";
    }

    touch(haylen::platform::Event::Type::TouchEnded, start - haylen::math::Vec2{0.0F, 80.0F});
    fixture.frames(3);
    EXPECT_LT(test::LuaUiFixture::getComponent(*gui, "content").getBounds().y, top - 40.0F);
    ASSERT_TRUE(getInput().isEditing());
    EXPECT_TRUE(events.empty()) << "The button under the finger takes no press.";
    edit("Ada L", 5, 5);
    EXPECT_EQ(getPublished().text, "Ada L");
}

// A finger that taps outside the field being edited ends the editing once it lifts, and the button it tapped takes the tap.
TEST_F(TextInputTest, EndsEditingWhenAFingerThatPressedOutsideTheFieldLiftsWithinTheSlop) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "textField", "id": "name"}, {"kind": "button", "id": "save", "text": "Save"}]})");
    focus(*gui, "name");
    const haylen::math::Vec2 button = test::LuaUiFixture::getComponent(*gui, "save").getBounds().getCenter();
    const haylen::math::Vec2 lift = button + haylen::math::Vec2{getUi().getBackend().getScrollArbiter().getDragSlop() * 0.5F, 0.0F};
    touch(haylen::platform::Event::Type::TouchBegan, button);
    fixture.frames(3);
    EXPECT_TRUE(getInput().isEditing()) << "The field edits while the finger is down.";

    touch(haylen::platform::Event::Type::TouchMoved, lift);
    fixture.frames(1);
    touch(haylen::platform::Event::Type::TouchEnded, lift);
    fixture.frames(3);
    EXPECT_FALSE(getInput().isEditing());
    EXPECT_NE(std::ranges::find(events, std::string("save:click {\"clicks\":1}")), events.end());
}

// A tap on another field moves the editing to it while the native field keeps editing, so the platform never closes its keyboard in between, as the focus moves between native fields.
TEST_F(TextInputTest, KeepsTheNativeInputWhenAFingerTapsAnotherField) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "textField", "id": "name"}, {"kind": "textField", "id": "crew", "keyboard": "number"}]})");
    const std::vector<TextInput::Field> fields = getInput().getVisibleFields();
    ASSERT_EQ(fields.size(), 2U);
    focus(*gui, "name");
    ASSERT_TRUE(getInput().isEditing());

    const haylen::math::Vec2 crew = test::LuaUiFixture::getComponent(*gui, "crew").getBounds().getCenter();
    touch(haylen::platform::Event::Type::TouchBegan, crew);
    fixture.frames(1);
    touch(haylen::platform::Event::Type::TouchEnded, crew);
    for (int frame = 0; frame < 6; ++frame) {
        fixture.frames(1);
        EXPECT_TRUE(getInput().isEditing()) << "The native input ends in frame " << frame << " after the tap.";
    }

    EXPECT_EQ(getPublished().id, fields[1].id);
    EXPECT_EQ(getPublished().options.keyboard, TextInput::Keyboard::Number);
}

// A finger that presses and lifts at once reaches the pointer of the UI as a press in one frame and a release in the next, and the native field of the first field reports its dismiss as the second one takes the focus of the page, after that press. The dismiss ends only the editing of its own field, so the tap still moves the editing to the field it tapped.
TEST_F(TextInputTest, MovesTheEditingWhenTheFieldThatEditedHearsItsDismissDuringAnInstantTap) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "textField", "id": "name"}, {"kind": "secretField", "id": "crew"}]})");
    const std::vector<TextInput::Field> fields = getInput().getVisibleFields();
    ASSERT_EQ(fields.size(), 2U);
    focus(*gui, "name");
    ASSERT_TRUE(getInput().isEditing());

    const haylen::math::Vec2 crew = test::LuaUiFixture::getComponent(*gui, "crew").getBounds().getCenter();
    touch(haylen::platform::Event::Type::TouchBegan, crew);
    touch(haylen::platform::Event::Type::TouchEnded, crew);
    fixture.frames(2);
    getEngine().handleEvent({.type = haylen::platform::Event::Type::TextAction, .textEdit = {.field = fields[0].id}, .textAction = TextInput::Action::Dismissed});
    for (int frame = 0; frame < 6; ++frame) {
        fixture.frames(1);
        EXPECT_TRUE(getInput().isEditing()) << "The native input ends in frame " << frame << " after the dismiss.";
    }

    EXPECT_EQ(getPublished().id, fields[1].id);
}

// A click that moves the mouse and presses at once, as the click of a tool, a pen or a remote desktop does, presses the field under it, also where the field lies over the surface of a sheet that the mouse hovered before, which takes the presses that no control takes.
TEST_F(TextInputTest, StartsEditingAFieldThatAClickReachesAtOnce) {
    fixture.runLua("local ui = require('haylen.ui') sheet = ui.present({build = function() return ui.column{padding = 24, gap = 160, ui.label{text = 'Name'}, ui.textField{id = 'name'}} end})");
    fixture.frames(60);
    const std::vector<TextInput::Field> fields = getInput().getVisibleFields();
    ASSERT_EQ(fields.size(), 1U);
    const haylen::math::Vec2 field = fields[0].bounds.getCenter();
    const haylen::math::Vec2 surface{field.x, fields[0].bounds.y - 20.0F};
    send({.type = haylen::platform::Event::Type::MouseMove, .position = surface});

    getEngine().handleEvent({.type = haylen::platform::Event::Type::MouseMove, .position = field});
    getEngine().handleEvent({.type = haylen::platform::Event::Type::MouseDown, .position = field});
    getEngine().handleEvent({.type = haylen::platform::Event::Type::MouseUp, .position = field});
    fixture.frames(4);
    ASSERT_TRUE(getInput().isEditing());
    EXPECT_EQ(getPublished().id, fields[0].id);
}

// A screen that builds its content again, as an app that rebuilds it on every change does, keeps the field being edited, with its text, its focus and the keyboard, and so does a field with an id whose siblings come and go.
TEST_F(TextInputTest, KeepsEditingWhenTheGuiBuildsTheFieldAgain) {
    auto gui = mount(R"({"kind": "scroll", "height": 600, "children": [{"kind": "column", "id": "content", "children": [{"kind": "label", "text": "Filter"}, {"kind": "filterField", "value": ""}]}]})");
    const std::vector<std::unique_ptr<haylen::ui::Component>>& children = test::LuaUiFixture::getComponent(*gui, "content").getChildren();
    ASSERT_EQ(children.size(), 2U);
    const haylen::math::Vec2 center = children[1]->getBounds().getCenter();
    touch(haylen::platform::Event::Type::TouchBegan, center);
    fixture.frames(2);
    touch(haylen::platform::Event::Type::TouchEnded, center);
    fixture.frames(3);
    ASSERT_TRUE(getInput().isEditing());
    edit("lamp", 4, 4);

    const std::uint64_t field = getPublished().id;
    gui->replaceChildren("content", haylen::core::Json::parse(R"([{"kind": "label", "text": "Filter"}, {"kind": "filterField", "value": "lamp"}])"));

    for (int frame = 0; frame < 3; ++frame) {
        fixture.frames(1);
        EXPECT_TRUE(getInput().isEditing());
    }

    EXPECT_EQ(getPublished().id, field);
    edit("lamps", 5, 5);
    EXPECT_EQ(getPublished().text, "lamps");

    // A field with an id keeps editing while a notice comes in above it.
    gui->replaceChildren("content", haylen::core::Json::parse(R"([{"kind": "label", "text": "Filter"}, {"kind": "filterField", "id": "filter", "value": "lamps"}])"));
    fixture.frames(1);
    gui->command(getUi().getContext(), "filter", "focus", haylen::core::Json::object());
    fixture.frames(2);
    ASSERT_TRUE(getInput().isEditing());
    const std::uint64_t named = getPublished().id;
    gui->replaceChildren("content", haylen::core::Json::parse(R"([{"kind": "label", "text": "Saved."}, {"kind": "label", "text": "Filter"}, {"kind": "filterField", "id": "filter", "value": "lamps"}])"));
    fixture.frames(2);
    EXPECT_TRUE(getInput().isEditing());
    EXPECT_EQ(getPublished().id, named);
}

// A press on the field being edited reaches the platform even when the caret stays where it was, so a native field whose keyboard hid shows it again, as a tap on a native field does.
TEST_F(TextInputTest, PublishesAPressOnTheFieldBeingEdited) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "textField", "id": "name", "value": "abc", "width": 600}]})");
    focus(*gui, "name");
    edit("abc", 3, 3);
    const std::uint64_t revision = getPublished().revision;

    const haylen::math::Rect2D field = test::LuaUiFixture::getComponent(*gui, "name").getBounds();
    const haylen::math::Vec2 end{field.getRight() - 20.0F, field.getCenter().y};
    touch(haylen::platform::Event::Type::TouchBegan, end);
    fixture.frames(1);
    touch(haylen::platform::Event::Type::TouchEnded, end);
    fixture.frames(2);
    EXPECT_GT(getPublished().revision, revision);
    EXPECT_EQ(getPublished().selectionStart, 3);
    EXPECT_TRUE(getInput().isEditing());
}

// The caret of a focused field takes the theme color for it, which a style changes like any other color.
TEST_F(TextInputTest, PaintsTheCaretWithTheThemeColor) {
    auto gui = mount(R"({"kind": "column", "style": {"colors": {"caret": "#FFFF0000"}}, "children": [{"kind": "textField", "id": "name"}]})");
    focus(*gui, "name");
    const haylen::math::Rect2D field = test::LuaUiFixture::getComponent(*gui, "name").getBounds();
    const haylen::ui::DrawListPlayer::Drawn drawn = test::UiFixture::inspect(getUi());
    const std::vector<haylen::graphics2d::Shape2D>& shapes = drawn.shapes;
    const auto caret = std::ranges::find_if(shapes, [&field](const haylen::graphics2d::Shape2D& shape) { return shape.color == haylen::math::Color::fromHex(0xFFFF0000U) && field.contains(shape.bounds.getCenter()); });
    EXPECT_NE(caret, shapes.end());
}

// A caret that blinks records its own layer alone, so the text of the field never records again while the caret goes on and off.
TEST_F(TextInputTest, BlinksTheCaretWithoutRecordingTheText) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "textField", "id": "name", "value": "Harbor"}]})");
    focus(*gui, "name");

    // The field starts to edit in the frame after the focus reaches it, and records its focused look then.
    fixture.frames(1);
    const haylen::ui::Component& field = test::LuaUiFixture::getComponent(*gui, "name");
    const std::uint64_t records = field.getPaintRecords();
    bool lit = false;
    bool dark = false;
    for (int frame = 0; frame < 30; ++frame) {
        fixture.frames(1, 0.05);
        const haylen::ui::DrawList& caret = field.getLayer(haylen::ui::PaintLayer::Caret);
        EXPECT_EQ(caret.getDraws().count<haylen::graphics2d::DrawList2D::Text>(), 0U);
        lit = lit || caret.getDraws().count<haylen::graphics2d::DrawList2D::Shape>() > 0U;
        dark = dark || caret.getDraws().count<haylen::graphics2d::DrawList2D::Shape>() == 0U;
    }

    EXPECT_TRUE(lit);
    EXPECT_TRUE(dark);
    EXPECT_EQ(field.getPaintRecords(), records);
}

// A selection that grows and shrinks records its own layer alone, so the text of the field never records again while the selection changes.
TEST_F(TextInputTest, ChangesTheSelectionWithoutRecordingTheText) {
    fixture.device().setNativeTextInput(false);
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "textField", "id": "name", "value": "Harbor"}]})");
    focus(*gui, "name");
    press(haylen::input::Key::End, 0);
    fixture.frames(2);
    const haylen::ui::Component& field = test::LuaUiFixture::getComponent(*gui, "name");
    const std::uint64_t records = field.getPaintRecords();
    ASSERT_EQ(field.getLayer(haylen::ui::PaintLayer::Selection).getDraws().count<haylen::graphics2d::DrawList2D::Shape>(), 0U);

    press(haylen::input::Key::Left, 0, {.shift = true});
    press(haylen::input::Key::Left, 0, {.shift = true});
    fixture.frames(2);
    ASSERT_EQ(getPublished().selectionStart, 4);
    const haylen::ui::DrawList& selection = field.getLayer(haylen::ui::PaintLayer::Selection);
    EXPECT_GT(selection.getDraws().count<haylen::graphics2d::DrawList2D::Shape>(), 0U);
    EXPECT_EQ(selection.getDraws().count<haylen::graphics2d::DrawList2D::Text>(), 0U);

    press(haylen::input::Key::Right, 0, {.shift = true});
    fixture.frames(2);
    EXPECT_EQ(getPublished().selectionStart, 5);
    EXPECT_GT(field.getLayer(haylen::ui::PaintLayer::Selection).getDraws().count<haylen::graphics2d::DrawList2D::Shape>(), 0U);
    EXPECT_EQ(field.getPaintRecords(), records);
}

// An anchored bar moves up with every other GUI, so its field rises above the keyboard and the lift settles there instead of growing every frame.
TEST_F(TextInputTest, LiftsAnchoredFieldsWithTheRestOfTheInterface) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "row", "anchor": "stretchBottom", "height": 80, "children": [{"kind": "textField", "id": "message", "grow": 1}]}]})");
    const haylen::math::Rect2D resting = test::LuaUiFixture::getComponent(*gui, "message").getBounds();
    focus(*gui, "message");

    send({.type = haylen::platform::Event::Type::KeyboardChanged, .keyboardFrame = {0.0F, 540.0F, 1920.0F, 540.0F}});
    fixture.frames(60);
    const haylen::math::Rect2D lifted = test::LuaUiFixture::getComponent(*gui, "message").getBounds();
    const float offset = getUi().getBackend().getKeyboardOffset();
    EXPECT_LE(lifted.getBottom(), 540.0F);
    EXPECT_GE(lifted.getBottom(), 500.0F);
    fixture.frames(60);
    EXPECT_EQ(getUi().getBackend().getKeyboardOffset(), offset);

    send({.type = haylen::platform::Event::Type::KeyboardChanged});
    fixture.frames(60);
    EXPECT_EQ(test::LuaUiFixture::getComponent(*gui, "message").getBounds(), resting);
}

// A press of the mouse on another control ends the editing of the field and presses the control, as a click outside a native field does.
TEST_F(TextInputTest, EndsEditingWhenTheMousePressesAnotherControl) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "textField", "id": "name"}, {"kind": "button", "id": "save", "text": "Save"}]})");
    const std::vector<TextInput::Field> fields = getInput().getVisibleFields();
    ASSERT_EQ(fields.size(), 1U);
    focus(*gui, "name");
    ASSERT_TRUE(getInput().isEditing());

    // The fields of the platform lie in the units of the window, so the button moves there by the place and the scale of the field.
    const haylen::math::Rect2D name = test::LuaUiFixture::getComponent(*gui, "name").getBounds();
    const float scale = fields[0].bounds.width / name.width;
    const haylen::math::Vec2 save = test::LuaUiFixture::getComponent(*gui, "save").getBounds().getCenter();
    const haylen::math::Vec2 button = fields[0].bounds.getMin() + (save - name.getMin()) * scale;
    send({.type = haylen::platform::Event::Type::MouseMove, .position = button});
    send({.type = haylen::platform::Event::Type::MouseDown, .position = button});
    send({.type = haylen::platform::Event::Type::MouseUp, .position = button});
    EXPECT_FALSE(getInput().isEditing());
    EXPECT_NE(std::ranges::find(events, std::string("save:click {\"clicks\":1}")), events.end());
}

// Where the system has no edit menu, a right click opens the menu of the UI at the pointer, whose commands select, cut and paste the text through the clipboard of the system, while a press on the menu keeps the field editing. A right click inside the selection keeps it.
TEST_F(TextInputTest, ShowsTheEditMenuOfTheUiAtARightClickWhereTheSystemHasNone) {
    using Command = TextInput::EditCommand;
    fixture.device().setNativeTextInput(false);
    fixture.device().setAccessibilityTreeWanted(true);
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "textField", "id": "name", "value": "Red fox", "width": 400}]})");
    const haylen::ui::TextSession& session = getUi().getBackend().getTextSession();
    const haylen::math::Rect2D name = test::LuaUiFixture::getComponent(*gui, "name").getBounds();
    const haylen::math::Vec2 end = toFramebuffer({name.getRight() - 8.0F, name.getCenter().y});

    click(end, haylen::input::MouseButton::Right);
    ASSERT_TRUE(getInput().isEditing());
    ASSERT_TRUE(session.getEditMenu().has_value());
    EXPECT_TRUE(session.getEditMenu()->atPoint);
    EXPECT_EQ(session.getEditMenu()->commands, (std::vector{Command::Paste, Command::SelectAll}));

    click(findElement("Select All").bounds.getCenter());
    ASSERT_TRUE(getInput().isEditing());
    EXPECT_EQ(getPublished().selectionStart, 0);
    EXPECT_EQ(getPublished().selectionEnd, 7);
    EXPECT_FALSE(session.getEditMenu().has_value());

    click(end, haylen::input::MouseButton::Right);
    ASSERT_TRUE(session.getEditMenu().has_value());
    EXPECT_EQ(session.getEditMenu()->commands, (std::vector{Command::Cut, Command::Copy, Command::Paste}));
    // The field cuts in the frame after the pick, and the GUI hears the change in the update of the frame after that.
    click(findElement("Cut").bounds.getCenter());
    fixture.frames(1);
    EXPECT_EQ(getPublished().text, "");
    EXPECT_EQ(fixture.device().getClipboard(), "Red fox");
    EXPECT_EQ(getLastEvent(), R"(name:change {"value":""})");

    // A line break becomes a space in a field of one line, as it does with the paste of the keys.
    fixture.device().writeClipboard("Blue\nwhale", [](haylen::platform::SystemAnswer) {});
    click(end, haylen::input::MouseButton::Right);
    click(findElement("Paste").bounds.getCenter());
    EXPECT_TRUE(getInput().isEditing());
    EXPECT_EQ(getPublished().text, "Blue whale");
    EXPECT_EQ(getPublished().selectionStart, 10);
}

// The texts that the UI writes by itself read in the language of the app once its catalog holds their keys, and in English until then.
TEST_F(TextInputTest, WritesTheTextsOfTheUiInTheLanguageOfTheApp) {
    fixture.device().setNativeTextInput(false);
    fixture.device().setAccessibilityTreeWanted(true);
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "textField", "id": "name", "value": "Red fox", "width": 400},
        {"kind": "chip", "id": "tag", "text": "Fox", "removable": true},
        {"kind": "keyCapture", "id": "jump", "placeholder": "Jump", "value": "key:leftShift"}
    ]})");
    // clang-format on
    const haylen::math::Rect2D name = test::LuaUiFixture::getComponent(*gui, "name").getBounds();
    click(toFramebuffer({name.getRight() - 8.0F, name.getCenter().y}), haylen::input::MouseButton::Right);
    EXPECT_NO_THROW(static_cast<void>(findElement("Select All")));
    EXPECT_NO_THROW(static_cast<void>(findElement("Remove")));
    EXPECT_EQ(findElement("Jump").value, "Left shift");

    // clang-format off
    fixture.runLua(R"(
        local localization = require('haylen.localization')
        localization.addTexts('pt-BR', {haylen = {ui = {selectAll = 'Selecionar tudo', remove = 'Remover', controls = {key = {leftShift = 'Shift esquerdo'}}}}})
        localization.setLanguage('pt-BR')
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_NO_THROW(static_cast<void>(findElement("Selecionar tudo")));
    EXPECT_NO_THROW(static_cast<void>(findElement("Remover")));
    EXPECT_NO_THROW(static_cast<void>(findElement("Paste"))) << "A key that the catalog lacks keeps its English text.";
    EXPECT_EQ(findElement("Jump").value, "Shift esquerdo");
}

// A finger held still on a word opens the menu of the UI as a row over the word, and its paste waits for the system to answer the read of the clipboard, so a read that the person refuses pastes nothing.
TEST_F(TextInputTest, ShowsTheEditMenuOfTheUiOverTheWordAFingerHolds) {
    fixture.device().setNativeTextInput(false);
    fixture.device().setAccessibilityTreeWanted(true);
    auto gui = mount(R"({"kind": "column", "padding": 200, "children": [{"kind": "textField", "id": "name", "value": "Red fox", "width": 400}]})");
    const haylen::ui::TextSession& session = getUi().getBackend().getTextSession();
    const haylen::math::Rect2D name = test::LuaUiFixture::getComponent(*gui, "name").getBounds();
    const haylen::math::Vec2 word{name.x + 20.0F, name.getCenter().y};
    touch(haylen::platform::Event::Type::TouchBegan, word);
    fixture.frames(static_cast<int>(getUi().getContext().getLongPressDuration() * 60.0F) + 4);
    touch(haylen::platform::Event::Type::TouchEnded, word);
    fixture.frames(3);

    ASSERT_TRUE(getInput().isEditing());
    ASSERT_TRUE(session.getEditMenu().has_value());
    EXPECT_FALSE(session.getEditMenu()->atPoint);
    EXPECT_EQ(getPublished().selectionStart, 0);
    EXPECT_EQ(getPublished().selectionEnd, 3);
    EXPECT_LE(findElement("Paste").bounds.getBottom(), getPublished().bounds.y);

    fixture.device().writeClipboard("Blue", [](haylen::platform::SystemAnswer) {});
    fixture.device().setClipboardAnswer({.state = haylen::platform::SystemAnswer::State::Denied, .message = "The person refused the paste."});
    const haylen::math::Vec2 paste = findElement("Paste").bounds.getCenter();
    send({.type = haylen::platform::Event::Type::TouchBegan, .touches = {{{.id = 2, .position = paste, .changed = true}}}, .touchCount = 1});
    send({.type = haylen::platform::Event::Type::TouchEnded, .touches = {{{.id = 2, .position = paste, .changed = true}}}, .touchCount = 1});
    fixture.frames(2);
    EXPECT_TRUE(getInput().isEditing());
    EXPECT_EQ(getPublished().text, "Red fox");
    EXPECT_FALSE(session.getEditMenu().has_value());
}

} // namespace haylen::lua::ui
