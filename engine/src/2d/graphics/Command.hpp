#pragma once

#include <cstdint>

#include "2d/graphics/Program.hpp"
#include "haylen/graphics/BlendMode.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Transform2D.hpp"

namespace haylen::graphics {
class TextureResource;
}

namespace haylen::graphics2d {

struct StaticBatchResource;

// One draw call: neighbouring draw items that share their state and continue each other's data.
struct Command {
    Program program = Program::Sprite;
    graphics::BlendMode::Type blend = graphics::BlendMode::Type::Alpha;
    std::uint32_t clip = 0;
    std::uint32_t fade = 0;
    std::uint32_t shade = 0;
    graphics::TextureResource* texture = nullptr;
    StaticBatchResource* batch = nullptr;
    std::int32_t bufferDraw = -1;
    math::Transform2D transform{};
    math::Color tint = math::Color::white();
    std::uint32_t first = 0;
    std::uint32_t count = 0;
    std::uint32_t cornerFirst = 0;
    std::uint32_t cornerCount = 0;
    std::uint8_t features = 0;
};

} // namespace haylen::graphics2d
