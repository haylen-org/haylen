#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::graphics3d {

// How an image gives the eyes what they see: both eyes see the whole image, the left eye sees its left half and the right eye its right half, or the left eye sees its top half and the right eye its bottom half, as stereo videos and panoramas lay their eyes out. A view of one eye sees the half of the eye of its camera, the left one unless the camera names the right one.
enum class ImageLayout3D : std::uint8_t {
    Mono,
    SideBySide,
    TopAndBottom,
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::ImageLayout3D> : EnumTable<haylen::graphics3d::ImageLayout3D> {
    static constexpr std::array<Entry, 3> kNames{{{"mono", Value::Mono}, {"sideBySide", Value::SideBySide}, {"topAndBottom", Value::TopAndBottom}}};
};

} // namespace haylen::core
