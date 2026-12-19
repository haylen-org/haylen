#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::core {

class Engine;

// The look of a scene transition. The scene manager eases the progress, renders the scenes before and after the change into the outgoing and incoming images and asks the effect to draw them over the frame. An effect that covers the screen at its switch progress holds there while the next scene loads, and an effect with a switch progress of 0 shows both scenes throughout and starts once the next scene loaded.
class TransitionEffect {
  public:
    // Where the motion of an effect goes on the screen, such as the slide of a scene, the edge of a wipe or a page that turns.
    enum class Direction : std::uint8_t {
        Left,
        Right,
        Up,
        Down,
        UpLeft,
        UpRight,
        DownLeft,
        DownRight,
    };

    // What an effect that a renderer offers by name takes from a change: where it moves and the color it passes through, which also shows behind the effects that uncover the screen.
    struct Options {
        Direction direction = Direction::Left;
        math::Color color = math::Color::black();
    };

    // The two images of a transition, each with the pixel size of the viewport, and the depth of the format that the effect names with `getDepthFormat` in a texture. The incoming image is empty until the next scene enters, and the outgoing image keeps the last frame of the scenes before the change once they stop rendering into it.
    struct Frames {
        graphics::RenderTarget outgoing;
        graphics::RenderTarget incoming;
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

    // Draws the effect over the frame at the eased progress, after every scene has rendered into its image, through any renderer that it reaches through the engine, such as the 2D renderer of its plugin.
    virtual void render(Engine& engine, const Frames& frames, float progress) = 0;
};

template <> struct EnumNames<haylen::core::TransitionEffect::Direction> : EnumTable<haylen::core::TransitionEffect::Direction> {
    static constexpr std::array<Entry, 8> kNames{{
        {"left", Value::Left},
        {"right", Value::Right},
        {"up", Value::Up},
        {"down", Value::Down},
        {"upLeft", Value::UpLeft},
        {"upRight", Value::UpRight},
        {"downLeft", Value::DownLeft},
        {"downRight", Value::DownRight},
    }};
};

} // namespace haylen::core
