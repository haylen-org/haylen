#include <gtest/gtest.h>

#include "input/EditingKeys.hpp"

namespace haylen::input {

// Each family of systems edits with its own keys, and a page takes both without letting the Control bindings of Apple platforms take the shortcuts of the others.
TEST(EditingKeysTest, BindsTheKeysOfEachSystem) {
    using Binding = EditingKeys::Binding;
    using Command = EditingKeys::Command;
    using Convention = EditingKeys::Convention;
    const KeyModifiers command{.super = true};
    const KeyModifiers option{.alt = true};
    const KeyModifiers control{.control = true};
    const KeyModifiers controlShift{.shift = true, .control = true};

    EXPECT_EQ(EditingKeys::find(Key::Left, command, Convention::Apple), (Binding{.command = Command::MoveRowLeft}));
    EXPECT_EQ(EditingKeys::find(Key::Left, option, Convention::Apple), (Binding{.command = Command::MoveWordBackward}));
    EXPECT_EQ(EditingKeys::find(Key::A, control, Convention::Apple), (Binding{.command = Command::MoveLineStart}));
    EXPECT_EQ(EditingKeys::find(Key::Z, {.shift = true, .super = true}, Convention::Apple), (Binding{.command = Command::Redo}));
    EXPECT_FALSE(EditingKeys::find(Key::Left, control, Convention::Apple));

    EXPECT_EQ(EditingKeys::find(Key::Left, controlShift, Convention::Standard), (Binding{.command = Command::MoveWordBackward, .extend = true}));
    EXPECT_EQ(EditingKeys::find(Key::A, control, Convention::Standard), (Binding{.command = Command::SelectAll}));
    EXPECT_EQ(EditingKeys::find(Key::Y, control, Convention::Standard), (Binding{.command = Command::Redo}));
    EXPECT_EQ(EditingKeys::find(Key::Delete, {.shift = true}, Convention::Standard), (Binding{.command = Command::Cut}));
    EXPECT_FALSE(EditingKeys::find(Key::Left, command, Convention::Standard));

    EXPECT_EQ(EditingKeys::find(Key::A, control, Convention::Browser), (Binding{.command = Command::SelectAll}));
    EXPECT_EQ(EditingKeys::find(Key::A, command, Convention::Browser), (Binding{.command = Command::SelectAll}));
    EXPECT_EQ(EditingKeys::find(Key::Left, option, Convention::Browser), (Binding{.command = Command::MoveWordBackward}));
    EXPECT_EQ(EditingKeys::find(Key::Left, control, Convention::Browser), (Binding{.command = Command::MoveWordBackward}));

    EXPECT_FALSE(EditingKeys::find(Key::B, {}, Convention::Standard));
}

} // namespace haylen::input
