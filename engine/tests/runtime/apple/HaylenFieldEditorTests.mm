#include <gtest/gtest.h>

#include <vector>

#include "haylen/platform/Event.hpp"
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

    // The actions that the editor sent since the last call, which the engine takes with its next frame.
    [[nodiscard]] std::vector<TextInput::Action> takeActions() {
        std::vector<TextInput::Action> actions;
        for (const Event& event : process.takePostedEvents()) {
            if (event.type == Event::Type::TextAction) {
                actions.push_back(event.textAction);
            }
        }

        return actions;
    }

    Process process{test::MinimalRuntime::get()};
    test::ScaledWindow window;
};

// The UI keeps the one history of a field, so the view that edits every field of the app has no step of its own, which AppKit would take back in the text of another field, such as a password.
TEST_F(HaylenFieldEditorTest, LeavesTheUndoAndTheRedoOfTheSystemToTheUi) {
    HaylenFieldEditor* editor = [HaylenFieldEditor new];
    [editor edit:{.id = 1, .revision = 1}];
    [editor insertText:@"secret" replacementRange:NSMakeRange(NSNotFound, 0)];
    EXPECT_FALSE(editor.undoManager.canUndo);
    [editor.undoManager undo];
    EXPECT_STREQ(editor.string.UTF8String, "secret");
    EXPECT_TRUE(takeActions().empty());

    [editor edit:{.id = 1, .revision = 1, .text = "secret", .options = {.canUndo = true}}];
    ASSERT_TRUE(editor.undoManager.canUndo);
    EXPECT_FALSE(editor.undoManager.canRedo);
    [editor undo:nil];
    EXPECT_EQ(takeActions(), std::vector{TextInput::Action::Undo});

    [editor edit:{.id = 1, .revision = 2, .options = {.canRedo = true}}];
    EXPECT_STREQ(editor.string.UTF8String, "");
    [editor redo:nil];
    EXPECT_EQ(takeActions(), std::vector{TextInput::Action::Redo});

    [editor finish];
    EXPECT_FALSE(editor.undoManager.canUndo || editor.undoManager.canRedo);
}

// An undo in the middle of a composition takes the whole composition back, so the view keeps none of the text that the input method marked.
TEST_F(HaylenFieldEditorTest, DropsACompositionThatTheUiTookBack) {
    HaylenFieldEditor* editor = [HaylenFieldEditor new];
    [editor edit:{.id = 1, .revision = 1, .text = "ab", .selectionStart = 2, .selectionEnd = 2}];
    [editor setMarkedText:@"ni" selectedRange:NSMakeRange(2, 0) replacementRange:NSMakeRange(NSNotFound, 0)];
    ASSERT_TRUE(editor.hasMarkedText);

    [editor edit:{.id = 1, .revision = 2, .text = "ab", .selectionStart = 2, .selectionEnd = 2}];
    EXPECT_FALSE(editor.hasMarkedText);
    EXPECT_STREQ(editor.string.UTF8String, "ab");
}

} // namespace haylen::platform::apple
