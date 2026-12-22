// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `dc0617670452c6841fafb3e897c9a1c184111174889575d6f3fe149b830479b4`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::ui {
// A state of a node that picks the styles of its parts, which a kind of a plugin reports as the bit `1 << value`.
enum class NodeState : std::uint32_t {
    Hovered,
    Pressed,
    Focused,
    FocusVisible,
    FocusWithin,
    Selected,
    Checked,
    Indeterminate,
    Expanded,
    Disabled,
    ReadOnly,
    Invalid,
    Editing,
    Empty,
    Dragging,
    DropTarget,
    Loading,
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::NodeState> : EnumTable<haylen::ui::NodeState> {
    static constexpr std::array<Entry, 17> kNames{{{"hovered", Value::Hovered}, {"pressed", Value::Pressed}, {"focused", Value::Focused}, {"focusVisible", Value::FocusVisible}, {"focusWithin", Value::FocusWithin}, {"selected", Value::Selected}, {"checked", Value::Checked}, {"indeterminate", Value::Indeterminate}, {"expanded", Value::Expanded}, {"disabled", Value::Disabled}, {"readOnly", Value::ReadOnly}, {"invalid", Value::Invalid}, {"editing", Value::Editing}, {"empty", Value::Empty}, {"dragging", Value::Dragging}, {"dropTarget", Value::DropTarget}, {"loading", Value::Loading}}};
};

} // namespace haylen::core
