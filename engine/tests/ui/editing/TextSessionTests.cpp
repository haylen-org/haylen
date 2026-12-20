#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/TextInput.hpp"
#include "platform/headless/HeadlessTextInput.hpp"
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

    platform::HeadlessTextInput& getInput() {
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

// A field being edited blinks its caret frame after frame without allocating, so a form that waits for the person costs nothing.
TEST_F(TextSessionTest, BlinksTheCaretWithoutAllocating) {
    ui.getFixture().device().setNativeTextInput(true);
    auto gui = ui.mount(R"({"kind": "textField", "id": "name", "value": "Island", "width": 400})");
    ui.frames(2);
    static_cast<void>(focus(*gui, "name"));
    ui.frames(120);

    const test::AllocationTracker tracker;
    ui.frames(150);
    EXPECT_EQ(tracker.getTotal(), 0U);
}

} // namespace haylen::ui
