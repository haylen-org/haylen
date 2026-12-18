#include <gtest/gtest.h>

#include <array>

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
        const TextInput::Options options{.keyboard = TextInput::Keyboard::Email, .returnKey = TextInput::ReturnKey::Send, .capitalization = TextInput::Capitalization::Words, .autocorrect = true, .maxLength = 64};
        return {.id = 7, .revision = 3, .text = "ana@example.com", .selectionStart = 4, .selectionEnd = 11, .bounds = {10.0F, 20.0F, 300.0F, 40.0F}, .caret = {120.0F, 22.0F, 2.0F, 36.0F}, .options = options};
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

// A platform without a text input of its own edits nothing, so the app types through the key and character events of the window.
TEST_F(TextInputServiceTest, EditsNothingOnAPlatformWithoutATextInput) {
    ContractTextInput absent{TextInputClient()};

    absent.edit(makeField());
    absent.setVisibleFields(std::array{makeField()}, 12.0F);
    absent.finish();

    EXPECT_FALSE(absent.isNative());
}

} // namespace haylen::platform
