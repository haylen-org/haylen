#pragma once

#include <cstdint>

namespace haylen::physics3d {

// Whether a new shape of a 3D character takes the place of the old one only where it overlaps nothing, or always, as a restored state asks.
enum class CharacterFit3D : std::uint8_t {
    Checked,
    Forced,
};

} // namespace haylen::physics3d
