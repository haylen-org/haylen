#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/platform/TextInputClient.hpp"
#include "platform/ContractTextInput.hpp"
#include "platform/TextInputService.hpp"
#include "platform/headless/HeadlessTextInput.hpp"

namespace haylen::platform {

class TextInputServiceTest : public ::testing::Test {
  protected:
    // A field with every option away from its default, so a part that the contract loses shows.
    [[nodiscard]] static TextInput::Field makeField() {
        const TextInput::Options options{.keyboard = TextInput::Keyboard::Email, .returnKey = TextInput::ReturnKey::Send, .capitalization = TextInput::Capitalization::Words, .autocorrect = true, .maxLength = 64, .contentType = TextInput::ContentType::CreditCardSecurityCode};
        return {.id = 7, .revision = 3, .text = "ana@example.com", .selectionStart = 4, .selectionEnd = 11, .bounds = {10.0F, 20.0F, 300.0F, 40.0F}, .caret = {120.0F, 22.0F, 2.0F, 36.0F}, .options = options, .form = 5, .windowStart = 1200};
    }

    bool native = false;
    HeadlessTextInput system{native};
    TextInputService service{[this]() -> TextInput& { return system; }};
    ContractTextInput input{service.getClient()};
};

TEST_F(TextInputServiceTest, HandsTheFieldBeingEditedThroughTheContract) {
    native = true;

    input.edit(makeField());
    input.finish();

    EXPECT_TRUE(input.isNative());
    ASSERT_EQ(system.getPublished().size(), 1U);
    EXPECT_EQ(system.getPublished().front(), makeField());
    EXPECT_FALSE(system.isEditing());
}

TEST_F(TextInputServiceTest, HandsTheFieldsOnTheScreenThroughTheContract) {
    TextInput::Field second = makeField();
    second.id = 8;
    second.text = "Island";
    const std::array fields{makeField(), second};

    input.setVisibleFields(fields, 12.0F);

    ASSERT_EQ(system.getVisibleFields().size(), 2U);
    EXPECT_EQ(system.getVisibleFields()[0], fields[0]);
    EXPECT_EQ(system.getVisibleFields()[1], fields[1]);
    EXPECT_EQ(system.getTapSlop(), 12.0F);
}

TEST_F(TextInputServiceTest, HandsTheSentFormsAndTheEditMenuThroughTheContract) {
    native = true;
    const std::array commands{TextInput::EditCommand::Copy, TextInput::EditCommand::SelectAll};

    input.submitForm(5);
    input.showEditMenu(7, {40.0F, 20.0F, 80.0F, 36.0F}, commands);

    EXPECT_EQ(system.getSubmittedForms(), std::vector<std::uint64_t>{5});
    ASSERT_TRUE(system.getEditMenu().has_value());
    EXPECT_EQ(system.getEditMenu()->field, 7U);
    EXPECT_EQ(system.getEditMenu()->target, (math::Rect2D{40.0F, 20.0F, 80.0F, 36.0F}));
    EXPECT_EQ(system.getEditMenu()->commands, std::vector<TextInput::EditCommand>(commands.begin(), commands.end()));

    input.hideEditMenu();
    EXPECT_FALSE(system.getEditMenu().has_value());
}

// A system without an edit menu of its own answers `unsupported`, so the UI shows its own menu.
TEST_F(TextInputServiceTest, RefusesTheEditMenuOfASystemWithoutOne) {
    try {
        input.showEditMenu(7, {}, std::array{TextInput::EditCommand::Paste});
        FAIL() << "The edit menu showed on a system without one.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_UNSUPPORTED);
    }

    EXPECT_FALSE(system.getEditMenu().has_value());
}

TEST_F(TextInputServiceTest, RefusesACommandThatTheContractDoesNotDescribe) {
    native = true;
    const std::array<std::uint32_t, 1> unknown{static_cast<std::uint32_t>(core::EnumNames<TextInput::EditCommand>::kNames.size())};

    EXPECT_THROW(service.getClient().showEditMenu(7, {}, unknown), core::ContractError);
    EXPECT_FALSE(system.getEditMenu().has_value());
}

// A platform without a text input of its own edits nothing and has no edit menu, so the app types through the key and character events of the window and the UI shows its own menu.
TEST_F(TextInputServiceTest, EditsNothingOnAPlatformWithoutATextInput) {
    ContractTextInput absent{TextInputClient()};

    absent.edit(makeField());
    absent.setVisibleFields(std::array{makeField()}, 12.0F);
    absent.submitForm(5);
    absent.hideEditMenu();
    absent.finish();

    EXPECT_FALSE(absent.isNative());
    EXPECT_THROW(absent.showEditMenu(7, {}, std::array{TextInput::EditCommand::Cut}), core::ContractError);
}

} // namespace haylen::platform
