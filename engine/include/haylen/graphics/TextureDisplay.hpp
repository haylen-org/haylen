#pragma once

#include <array>
#include <cstdint>
#include <optional>

#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/Device.hpp"

namespace haylen::graphics {

// How `Device::displayTexture` shows one layer of one mip level of a texture as a picture, such as the texture window of the debug tools does.
struct TextureDisplay {
    // The channels that show: the colors with their alpha, the colors alone, or one channel as gray.
    enum class Channels : std::uint8_t {
        Rgba,
        Rgb,
        Red,
        Green,
        Blue,
        Alpha,
    };

    // The mip level, and the layer of an array, the face of a cube, the face of a cube of a cube array or the slice of a volume.
    Device::TextureLayer place{};

    // Unset, a texture shows its colors with their alpha, a render target its colors alone, since what its alpha holds seldom covers anything, and a depth or a format of one channel shows as gray.
    std::optional<Channels> channels{};

    // The values that show black and white, for depths, light above 1 and values that lie close together.
    float low = 0.0F;
    float high = 1.0F;
};

} // namespace haylen::graphics

namespace haylen::core {

template <> struct EnumNames<haylen::graphics::TextureDisplay::Channels> : EnumTable<haylen::graphics::TextureDisplay::Channels> {
    static constexpr std::array<Entry, 6> kNames{{{"rgba", Value::Rgba}, {"rgb", Value::Rgb}, {"red", Value::Red}, {"green", Value::Green}, {"blue", Value::Blue}, {"alpha", Value::Alpha}}};
};

} // namespace haylen::core
