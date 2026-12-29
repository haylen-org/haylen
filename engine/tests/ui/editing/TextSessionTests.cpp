#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/input/MouseButton.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Ui.hpp"
#include "runtime/headless/TextInput.hpp"
#include "support/AllocationTracker.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

// Keeps the focused text field of the UI above the on-screen keyboard of the platform.
class TextSessionTest : public ::testing::Test {
  protected:
    void moveKeyboard(float top) {
        ui.getEngine().handleEvent({.type = platform::Event::Type::KeyboardChanged, .keyboardFrame = {0.0F, top, 1920.0F, 1080.0F - top}});
    }

    // Starts editing a field of a GUI in the native field of the platform and returns the field as the platform has it.
    platform::TextInput::Field focus(ui::Gui& gui, std::string_view id) {
        gui.command(ui.getUi().getContext(), id, "focus", core::Json::object());
        ui.frames(2);
        const std::vector<platform::TextInput::Field>& published = getInput().getPublished();
        if (published.empty()) {
            throw std::runtime_error("The platform has no field.");
        }

        return published.back();
    }

    platform::headless::TextInput& getInput() {
        return ui.getFixture().device().getPlatformTextInput();
    }

    test::UiFixture ui;
};

// The platform reports every step of the animation of the keyboard, and the field rides on each one in the next frame instead of gliding after it.
TEST_F(TextSessionTest, FollowsEachStepOfTheKeyboard) {
    auto gui = ui.mount(R"({"kind": "column", "children": [{"kind": "spacer", "height": 900}, {"kind": "textField", "id": "name", "width": 400}]})");
    ui.click(ui.getBounds(*gui, "name").getCenter());
    ui.frames(2);

    for (const float top : {900.0F, 800.0F, 700.0F, 600.0F}) {
        moveKeyboard(top);
        ui.frames(1);
        const float bottom = ui.getBounds(*gui, "name").getBottom();
        EXPECT_NEAR(bottom, top - 16.0F, 1.0F) << "The field lags behind a keyboard whose top lies at " << top << ".";
    }
}

// A password manager reads the whole form as its first field starts to edit, also in the first frame of the form, so the platform knows every field by then.
TEST_F(TextSessionTest, HandsThePlatformTheFieldsOfAFormBeforeOneOfThemEdits) {
    ui.getFixture().device().setNativeTextInput(true);
    // clang-format off
    auto gui = ui.getUi().createGui(core::Json::parse(R"({"kind": "form", "children": [{"kind": "textField", "id": "user", "contentType": "username"}, {"kind": "secretField", "id": "password", "contentType": "password"}]})"), Placement::Screen);
    // clang-format on
    ui.getUi().mount(gui, 0);
    gui->command(ui.getUi().getContext(), "user", "focus", core::Json::object());
    for (int frame = 0; frame < 5 && getInput().getPublished().empty(); ++frame) {
        ui.frames();
    }

    ASSERT_EQ(getInput().getPublished().size(), 1U);
    EXPECT_EQ(getInput().getFieldsAtEdit(), 2U);
}

// The platform hears what each field holds and the form it belongs to, so the system fills the fields of a form together, and a field outside every form belongs to none.
TEST_F(TextSessionTest, HandsThePlatformTheContentTypeAndTheFormOfEachField) {
    ui.getFixture().device().setNativeTextInput(true);
    // clang-format off
    auto gui = ui.mount(R"({"kind": "column", "children": [
        {"kind": "form", "children": [{"kind": "textField", "id": "user", "contentType": "username"}, {"kind": "secretField", "id": "password", "contentType": "password"}]},
        {"kind": "textField", "id": "search"}
    ]})");
    // clang-format on
    ui.frames(2);

    const std::vector<platform::TextInput::Field>& visible = getInput().getVisibleFields();
    ASSERT_EQ(visible.size(), 3U);
    EXPECT_EQ(visible[0].options.contentType, platform::TextInput::ContentType::Username);
    EXPECT_EQ(visible[1].options.contentType, platform::TextInput::ContentType::Password);
    EXPECT_EQ(visible[2].options.contentType, platform::TextInput::ContentType::None);
    EXPECT_NE(visible[0].form, 0U);
    EXPECT_EQ(visible[1].form, visible[0].form);
    EXPECT_EQ(visible[2].form, 0U);

    const platform::TextInput::Field user = focus(*gui, "user");
    EXPECT_EQ(user.form, visible[0].form);
    EXPECT_EQ(user.options.contentType, platform::TextInput::ContentType::Username);
}

// Submitting a field of a form sends the form to the platform, so the system offers to keep what its fields hold, and the form reports it, while a field outside every form sends nothing.
TEST_F(TextSessionTest, SendsTheFormOfASubmittedField) {
    ui.getFixture().device().setNativeTextInput(true);
    // clang-format off
    auto gui = ui.mount(R"({"kind": "column", "children": [
        {"kind": "form", "id": "signIn", "children": [{"kind": "textField", "id": "user"}, {"kind": "secretField", "id": "password"}]},
        {"kind": "textField", "id": "search"}
    ]})");
    // clang-format on
    ui.frames(2);

    const platform::TextInput::Field search = focus(*gui, "search");
    ui.getEngine().handleEvent({.type = platform::Event::Type::TextAction, .textEdit = {.field = search.id}, .textAction = platform::TextInput::Action::Submit});
    ui.frames(2);
    EXPECT_TRUE(getInput().getSubmittedForms().empty());

    const platform::TextInput::Field password = focus(*gui, "password");
    ui.getEngine().handleEvent({.type = platform::Event::Type::TextAction, .textEdit = {.field = password.id}, .textAction = platform::TextInput::Action::Submit});
    ui.frames(2);
    EXPECT_EQ(getInput().getSubmittedForms(), std::vector<std::uint64_t>{password.form});
    EXPECT_EQ(ui.findLastEvent("submit").id, "signIn");
}

// The platform hears the text that every field on screen holds, the secret of a password field included, and hears it again once the person edits it, so the system keeps what a sent form holds.
TEST_F(TextSessionTest, HandsThePlatformTheTextOfEveryVisibleField) {
    ui.getFixture().device().setNativeTextInput(true);
    // clang-format off
    auto gui = ui.mount(R"({"kind": "form", "children": [
        {"kind": "textField", "id": "user", "value": "ana@island.dev"}, {"kind": "secretField", "id": "password", "value": "tide-42"}
    ]})");
    // clang-format on
    ui.frames(2);

    const std::vector<platform::TextInput::Field>& visible = getInput().getVisibleFields();
    ASSERT_EQ(visible.size(), 2U);
    EXPECT_EQ(visible[0].text, "ana@island.dev");
    EXPECT_EQ(visible[1].text, "tide-42");

    const platform::TextInput::Field password = focus(*gui, "password");
    ui.getEngine().handleEvent({.type = platform::Event::Type::TextEdited, .textEdit = {.field = password.id, .revision = password.revision, .text = "tide-421", .selectionStart = 8, .selectionEnd = 8}});
    ui.getEngine().handleEvent({.type = platform::Event::Type::TextAction, .textEdit = {.field = password.id}, .textAction = platform::TextInput::Action::Submit});
    ui.frames(2);
    EXPECT_EQ(getInput().getVisibleFields()[1].text, "tide-421");
    EXPECT_EQ(getInput().getSubmittedForms(), std::vector<std::uint64_t>{password.form});
}

// A value that the system fills into a field of a form replaces the text of that field, the one being edited as an edit of its native field and the others as they draw, and each reports the change.
TEST_F(TextSessionTest, FillsTheFieldsOfAFormWithTheValuesOfTheSystem) {
    ui.getFixture().device().setNativeTextInput(true);
    auto gui = ui.mount(R"({"kind": "form", "children": [{"kind": "textField", "id": "user", "contentType": "username"}, {"kind": "secretField", "id": "password", "contentType": "password"}]})");
    ui.frames(2);

    const platform::TextInput::Field user = focus(*gui, "user");
    const std::vector<platform::TextInput::Field>& visible = getInput().getVisibleFields();
    ASSERT_EQ(visible.size(), 2U);
    const std::uint64_t password = visible[1].id;
    ui.getEngine().handleEvent({.type = platform::Event::Type::TextAutofilled, .textEdit = {.field = user.id, .text = "ana@island.dev"}});
    ui.getEngine().handleEvent({.type = platform::Event::Type::TextAutofilled, .textEdit = {.field = password, .text = "tide-42"}});
    ui.frames(2);

    EXPECT_EQ(getInput().getPublished().back().text, "ana@island.dev");
    EXPECT_EQ(getInput().getPublished().back().selectionStart, 14);
    const test::RecordedEvent& changed = ui.findLastEvent("change");
    EXPECT_EQ(changed.id, "password");
    EXPECT_EQ(changed.value.at("value"), "tide-42");
}

// A return key labelled `next` moves the editing to the next field of the form, past a control that is no field, and the last field of the form submits it, while the fields outside every form walk among themselves.
TEST_F(TextSessionTest, MovesTheReturnKeyNextToTheNextFieldOfItsForm) {
    ui.getFixture().device().setNativeTextInput(true);
    // clang-format off
    auto gui = ui.mount(R"({"kind": "column", "children": [
        {"kind": "textField", "id": "search", "returnKey": "next"},
        {"kind": "form", "id": "signIn", "children": [
            {"kind": "textField", "id": "user", "returnKey": "next"},
            {"kind": "checkbox", "id": "remember", "text": "Remember me"},
            {"kind": "secretField", "id": "password", "returnKey": "next"}
        ]},
        {"kind": "textField", "id": "notes", "returnKey": "next"}
    ]})");
    // clang-format on
    ui.frames(2);
    const std::vector<platform::TextInput::Field> visible = getInput().getVisibleFields();
    ASSERT_EQ(visible.size(), 4U);

    const platform::TextInput::Field user = focus(*gui, "user");
    ui.getEngine().handleEvent({.type = platform::Event::Type::TextAction, .textEdit = {.field = user.id}, .textAction = platform::TextInput::Action::Submit});
    ui.frames(3);
    ASSERT_TRUE(getInput().isEditing());
    EXPECT_EQ(getInput().getPublished().back().id, visible[2].id);

    ui.getEngine().handleEvent({.type = platform::Event::Type::TextAction, .textEdit = {.field = visible[2].id}, .textAction = platform::TextInput::Action::Submit});
    ui.frames(3);
    EXPECT_FALSE(getInput().isEditing());
    EXPECT_EQ(getInput().getSubmittedForms(), std::vector<std::uint64_t>{user.form});

    const platform::TextInput::Field search = focus(*gui, "search");
    ui.getEngine().handleEvent({.type = platform::Event::Type::TextAction, .textEdit = {.field = search.id}, .textAction = platform::TextInput::Action::Submit});
    ui.frames(3);
    EXPECT_EQ(getInput().getPublished().back().id, visible[3].id);
}

// The keys that the UI reads itself, as on Windows and Linux, follow the return key of the field too, past a field that is disabled.
TEST_F(TextSessionTest, MovesTheEnterKeyToTheNextFieldThatTakesText) {
    // clang-format off
    auto gui = ui.mount(R"({"kind": "column", "children": [
        {"kind": "textField", "id": "name", "returnKey": "next"},
        {"kind": "textField", "id": "code", "enabled": false},
        {"kind": "textField", "id": "city", "returnKey": "next"}
    ]})");
    // clang-format on
    focus(*gui, "name");
    ui.key(input::Key::Enter);
    ui.frames(3);
    EXPECT_TRUE(ui.isFocused(*gui, "city"));
    EXPECT_EQ(ui.countEvents("name:submit"), 0U);

    ui.key(input::Key::Enter);
    ui.frames(3);
    EXPECT_EQ(ui.findLastEvent("submit").id, "city");
}

// A form that disables its fields while it is on its way closes the keyboard, and the same field takes the next tap once it is enabled again.
TEST_F(TextSessionTest, EndsTheEditingOfAFieldThatTheAppDisables) {
    ui.getFixture().device().setNativeTextInput(true);
    auto gui = ui.mount(R"({"kind": "column", "children": [{"kind": "textField", "id": "name", "value": "Ana"}, {"kind": "textEditor", "id": "notes", "height": 200}]})");
    for (const std::string id : {"name", "notes"}) {
        focus(*gui, id);
        ASSERT_TRUE(getInput().isEditing()) << id;

        gui->set(id, {{"enabled", false}});
        ui.frames(2);
        EXPECT_FALSE(getInput().isEditing()) << id;
        EXPECT_EQ(getInput().getVisibleFields().size(), 1U) << id;

        gui->set(id, {{"enabled", true}});
        ui.frames(2);
        ui.click(ui.getBounds(*gui, id).getCenter());
        ui.frames(2);
        EXPECT_TRUE(getInput().isEditing()) << id;
    }
}

// A right click opens the edit menu of the system at the pointer and starts the editing of the field, and a secret field offers only paste and select all, since it hands nothing to the clipboard. The menu hides once the editing ends.
TEST_F(TextSessionTest, OpensTheEditMenuOfTheSystemAtARightClick) {
    ui.getFixture().device().setNativeTextInput(true);
    auto gui = ui.mount(R"({"kind": "column", "children": [{"kind": "secretField", "id": "password", "value": "tide-42", "width": 400}, {"kind": "button", "id": "send", "text": "Send"}]})");
    ui.frames(2);
    const math::Vec2 point = ui.getBounds(*gui, "password").getCenter();
    ui.pointer(platform::Event::Type::MouseMove, point);
    ui.frames(1);
    ui.pointer(platform::Event::Type::MouseDown, point, input::MouseButton::Right);
    ui.pointer(platform::Event::Type::MouseUp, point, input::MouseButton::Right);
    ui.frames(4);

    ASSERT_TRUE(getInput().isEditing());
    const std::optional<platform::headless::TextInput::EditMenu>& menu = getInput().getEditMenu();
    ASSERT_TRUE(menu.has_value());
    EXPECT_EQ(menu->field, getInput().getPublished().back().id);
    EXPECT_EQ(menu->commands, (std::vector{platform::TextInput::EditCommand::Paste, platform::TextInput::EditCommand::SelectAll}));
    EXPECT_FLOAT_EQ(menu->target.width, 0.0F);

    const std::uint64_t field = menu->field;
    ui.getEngine().handleEvent({.type = platform::Event::Type::TextCommand, .textEdit = {.field = field}, .textCommand = platform::TextInput::EditCommand::SelectAll});
    ui.frames(2);
    ui.getEngine().handleEvent({.type = platform::Event::Type::TextCommand, .textEdit = {.field = field}, .textCommand = platform::TextInput::EditCommand::Copy});
    ui.frames(2);
    EXPECT_EQ(getInput().getPublished().back().selectionEnd, 7);
    EXPECT_EQ(ui.getFixture().device().getClipboard(), "");

    ui.click(*gui, "send");
    ui.frames(2);
    EXPECT_FALSE(getInput().isEditing());
    EXPECT_FALSE(getInput().getEditMenu().has_value());
}

// A field being edited blinks its caret frame after frame without allocating, so a form that waits for the person costs nothing.
TEST_F(TextSessionTest, BlinksTheCaretWithoutAllocating) {
    ui.getFixture().device().setNativeTextInput(true);
    auto gui = ui.mount(R"({"kind": "textField", "id": "name", "value": "Island", "width": 400})");
    ui.frames(2);
    static_cast<void>(focus(*gui, "name"));
    ui.frames(120);
    const DrawList& caret = test::UiFixture::getComponent(*gui, "name").getLayer(PaintLayer::Caret);
    int lit = 0;

    const test::AllocationTracker tracker;
    for (int frame = 0; frame < 150; ++frame) {
        ui.frames(1);
        lit += caret.getDraws().count<graphics2d::DrawList2D::Shape>() > 0U ? 1 : 0;
    }

    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_GT(lit, 0);
    EXPECT_LT(lit, 150);
}

} // namespace haylen::ui
