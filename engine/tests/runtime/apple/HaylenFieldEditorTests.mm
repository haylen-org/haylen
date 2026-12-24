#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/platform/TextInput.hpp"
#include "runtime/Process.hpp"
#import "runtime/apple/HaylenFieldEditor.h"
#include "support/MinimalRuntime.hpp"
#include "support/ScaledWindow.hpp"

namespace haylen::platform::apple {

class HaylenFieldEditorTest : public ::testing::Test {
  protected:
    void SetUp() override {
        process.setWindow(&window);
    }

    void TearDown() override {
        process.setWindow(nullptr);
    }

    static TextInput::Field describe(std::uint64_t id, std::uint64_t revision, std::string_view text) {
        const int end = static_cast<int>(text.size());
        return {.id = id, .revision = revision, .text = std::string(text), .selectionStart = end, .selectionEnd = end};
    }

    Process process{test::MinimalRuntime::get()};
    test::ScaledWindow window;
};

// One view edits every field, and AppKit fails with an exception when it undoes a step outside of the text, or types there what the person wrote in the field before.
TEST_F(HaylenFieldEditorTest, UndoesOnlyWhatThePersonTypedIntoTheTextThatShows) {
    HaylenFieldEditor* editor = [HaylenFieldEditor new];
    const auto type = [editor](NSString* text) { [editor insertText:text replacementRange:NSMakeRange(NSNotFound, 0)]; };

    [editor edit:describe(1, 1, "")];
    type(@"secret");
    [editor.undoManager undo];
    EXPECT_STREQ(editor.string.UTF8String, "");
    EXPECT_TRUE(editor.undoManager.canRedo);

    [editor edit:describe(2, 1, "")];
    EXPECT_FALSE(editor.undoManager.canRedo) << "the text of one field would come back in another";

    type(@"harbor");
    [editor edit:describe(2, 2, "ab")];
    EXPECT_FALSE(editor.undoManager.canUndo) << "a step holds places of a text that the app replaced";

    type(@"c");
    EXPECT_STREQ(editor.string.UTF8String, "abc");
    [editor.undoManager undo];
    EXPECT_STREQ(editor.string.UTF8String, "ab");
}

} // namespace haylen::platform::apple
