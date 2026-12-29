#pragma once

#include <cstdint>

#include "2d/graphics/Program2D.hpp"
#include "haylen/2d/graphics/DrawOrder2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/graphics/BlendMode.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Transform2D.hpp"

namespace haylen::graphics {
class TextureResource;
}

namespace haylen::graphics2d {

struct StaticBatchResource2D;

// One recorded draw. The items of a canvas are sorted by key, then by sort id and then by sequence before they become commands.
struct DrawItem2D {
    std::uint64_t key = 0;
    std::uint32_t sortId = 0;
    std::uint32_t sequence = 0;
    Program2D program = Program2D::Sprite;
    graphics::BlendMode::Type blend = graphics::BlendMode::Type::Alpha;
    std::uint32_t clip = 0;
    std::uint32_t fade = 0;
    std::uint32_t shade = 0;

    // The part of its texture that a shape shows, counted from 1 in the parts of the frame, or 0 for the whole texture.
    std::uint32_t part = 0;
    graphics::TextureResource* texture = nullptr;
    StaticBatchResource2D* batch = nullptr;

    // The buffers of a draw that the GPU writes, in the buffer draws of the frame, or none.
    std::int32_t bufferDraw = -1;

    // The transform from the coordinates of the draw to those of its canvas, and the color its result multiplies by, which the transforms and tints pushed around it make.
    math::Transform2D transform{};
    math::Color tint = math::Color::white();
    std::uint32_t first = 0;
    std::uint32_t count = 0;

    // The strip of the outline that the instances draw instead of the quad, as its first corner and its count of corners in the corners of the frame, or no corners for the quad.
    std::uint32_t cornerFirst = 0;
    std::uint32_t cornerCount = 0;

    // A distortion draw goes into the distortion map of its canvas instead of its image.
    bool distortion = false;

    // The features of the variant of the program that draws it, which boxes, the batches of several textures and the images of groups with a filter take.
    std::uint8_t features = 0;

    // Whether every shape is known to be a rectangle or a circle, which the smaller program of shapes draws.
    bool even = false;

    // Orders draws by layer, shifted by the layer offset in effect, and inside a layer by depth or by the y the draw stands on, moved by its sort offset, when the canvas sorts that way.
    [[nodiscard]] static std::uint64_t makeKey(const DrawOrder2D& order, int layerOffset, Renderer2D::SortMode mode, float standingY) noexcept;

  private:
    [[nodiscard]] static std::uint32_t sortableFloat(float value) noexcept;
};

} // namespace haylen::graphics2d
