#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::ui {

// The layers that the style of a node resolves from, in the order each applies over the ones before it: the defaults of its kind with the style and the variants that a kind added while the app runs gives itself, the component style of its kind in its theme, that of its variant, its classes in their order and its own style.
enum class StyleLayer : std::uint8_t {
    Kind,
    Theme,
    Variant,
    Class,
    Node,
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::StyleLayer> : EnumTable<haylen::ui::StyleLayer> {
    static constexpr std::array<Entry, 5> kNames{{{"kind", Value::Kind}, {"theme", Value::Theme}, {"variant", Value::Variant}, {"class", Value::Class}, {"node", Value::Node}}};
};

} // namespace haylen::core
