#pragma once

#include <cstdint>
#include <optional>

#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/scenes/Direction.hpp"

namespace haylen::core {

class Engine;

// The look of a scene transition. The scene manager eases the progress, renders the scenes before and after the change into the outgoing and incoming images and asks the effect to draw them over the frame. An effect that covers the screen at its switch progress holds there while the next scene loads, and an effect with a switch progress of 0 shows both scenes throughout and starts once the next scene loaded.
class TransitionEffect {
  public:
    // What an effect that a renderer offers by name takes from a change: where it moves and the color it passes through, which also shows behind the effects that uncover the screen.
    struct Options {
        scenes::Direction direction = scenes::Direction::Left;
        math::Color color = math::Color::black();
    };

    // The two images of a transition, each with the pixel size of the viewport, and the depth of the format that the effect names with `getDepthFormat` in a texture. The incoming image is empty until the next scene enters, and the outgoing image keeps the last frame of the scenes before the change once they stop rendering into it.
    struct Frames {
        graphics::RenderTarget outgoing;
        graphics::RenderTarget incoming;
    };

    enum class Image : std::uint8_t {
        Outgoing,
        Incoming,
    };

    // How an image shows on the screen as a whole, for what lies over the images and never draws into them, the native views of the platform. The rectangles count in the size of the visible area of the screen, from 0 to 1, so an image that fills it lies at `{0, 0, 1, 1}`.
    struct Placement {
        // Where the whole image lies, which moves and scales what follows it.
        math::Rect2D area{0.0F, 0.0F, 1.0F, 1.0F};
        // The part of the screen that shows the image.
        math::Rect2D shown{0.0F, 0.0F, 1.0F, 1.0F};
        float opacity = 1.0F;

        [[nodiscard]] bool operator==(const Placement&) const = default;
    };

    virtual ~TransitionEffect() = default;

    // Returns the eased progress, from 0 to 1, at which the effect covers the whole screen, where the scenes change, or 0 for an effect that shows both scenes throughout.
    [[nodiscard]] virtual float getSwitchProgress() const noexcept = 0;

    // Returns the eased progress after which an effect that shows both scenes no longer draws the outgoing image, where the scenes that leave the stack exit. An effect that covers the screen exits at its switch progress.
    [[nodiscard]] virtual float getExitProgress() const noexcept = 0;

    // Returns the format of the depth that the images keep in a texture for an effect that reads how far the surfaces of the scenes lie, which the 3D views that draw into the images fill, or nothing for an effect that reads their colors alone.
    [[nodiscard]] virtual std::optional<gpu::Device::PixelFormat> getDepthFormat() const noexcept {
        return std::nullopt;
    }

    // Returns how an image shows at the eased progress, or nothing for an image that does not show, or that shows in a way that nothing over it could follow, such as in pieces, turned or behind the other image. The native views of its scenes then stay hidden until they stand alone on the screen, which is what an effect that does not tell gets.
    [[nodiscard]] virtual std::optional<Placement> getPlacement(Image /*image*/, float /*progress*/) const {
        return std::nullopt;
    }

    // Draws the effect over the frame at the eased progress, after every scene has rendered into its image, through any renderer that it reaches through the engine, such as the 2D renderer of its plugin.
    virtual void render(Engine& engine, const Frames& frames, float progress) = 0;
};

} // namespace haylen::core
