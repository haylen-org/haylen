#include "ui/PixelReads.hpp"

#include <utility>

#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/Sprite2D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/RenderTarget.hpp"

namespace haylen::ui {

void PixelReads::add(const graphics::Texture& texture, const math::Rect2D& source, Done done, core::Lifetime owner) {
    waiting.push_back({.texture = texture, .source = source, .done = std::move(done), .owner = std::move(owner)});
}

// The pixel draws alone over a cleared target, so the target holds its color and alpha as the picture does.
void PixelReads::render(graphics2d::Renderer2D& renderer, graphics::Device& device) {
    graphics2d::Camera2D camera;
    camera.anchor = graphics2d::Camera2D::Anchor::TopLeft;
    for (Read& read : waiting) {
        if (read.owner.isEnded()) {
            continue;
        }

        const graphics::RenderTarget target = device.createRenderTarget(1, 1, {.filter = graphics::Texture::Filter::Nearest}, {.announcesLoss = false});
        renderer.beginTarget(target, camera, {.clear = math::Color::transparent(), .debugDrawings = false});
        renderer.draw({.texture = read.texture, .source = read.source, .size = {1.0F, 1.0F}, .pivot = {0.0F, 0.0F}});

        // clang-format off
        device.readTarget(target, [done = std::move(read.done)](core::Result<graphics::Image> image) {
            if (!image.isOk()) {
                core::Log::warning("The color of a pixel of an image view could not be read back from the GPU, so its pixel event carries no color. {}", image.getFailure().message);
                done(std::nullopt);
                return;
            }

            done(image.getValue().getPixel(0, 0));
        }, read.owner);
        // clang-format on
    }

    waiting.clear();
}

} // namespace haylen::ui
