#pragma once

#include <functional>
#include <optional>
#include <vector>

#include "haylen/core/Lifetime.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics {
class Device;
}

namespace haylen::graphics2d {
class Renderer2D;
}

namespace haylen::ui {

// Reads single pixels of the pictures of the UI back from the GPU. Each read draws its pixel into a render target of one pixel before the UI draws its frame, and the device hands the straight color back on the frame thread once the GPU drew it, a frame or more later.
class PixelReads final {
  public:
    // Takes the color, or nothing when the device could not read it back.
    using Done = std::function<void(std::optional<math::Color> color)>;

    // Reads the pixel of the texture at `source`, a rectangle of one pixel in its pixels, as the UI draws its next frame, and hands it to `done` unless `owner` ended by then.
    void add(const graphics::Texture& texture, const math::Rect2D& source, Done done, core::Lifetime owner);

    // Draws the pixel of every read that waits and starts reading it back.
    void render(graphics2d::Renderer2D& renderer, graphics::Device& device);

  private:
    struct Read {
        graphics::Texture texture;
        math::Rect2D source;
        Done done;
        core::Lifetime owner;
    };

    std::vector<Read> waiting;
};

} // namespace haylen::ui
