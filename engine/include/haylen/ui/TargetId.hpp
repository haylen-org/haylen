#pragma once

#include <cstdint>

namespace haylen::ui {

// The id of a place the focus can go, a control or a part of one, which stays the same while its GUI builds the node again, and 0 for no place.
using TargetId = std::uint32_t;

} // namespace haylen::ui
