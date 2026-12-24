#pragma once

#include <cstdint>

namespace haylen::graphics3d {

// What a surface writes into a mask: the style of its outline, or for a pick its number, the least alpha that a blended surface counts with and the texel that the draw fills.
struct MaskInk3D {
    // What the layers of the surfaces of a mask leave in it: the nearest surface, the sum of every surface, or the edges of the triangles of every surface, those in sight over the hidden ones.
    enum class Layers : std::uint8_t {
        Nearest,
        Sum,
        Edges,
    };

    enum class Texel : std::uint8_t {
        None,
        Number,
        Distance,
    };

    float value = 0.0F;
    float minAlpha = 0.0F;
    Texel texel = Texel::None;
    Layers layers = Layers::Nearest;

    [[nodiscard]] bool operator==(const MaskInk3D&) const noexcept = default;
};

} // namespace haylen::graphics3d
