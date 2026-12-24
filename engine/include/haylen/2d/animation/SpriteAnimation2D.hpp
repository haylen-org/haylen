#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "haylen/2d/animation/SpriteFrame2D.hpp"
#include "haylen/animation/Loop.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::animation2d {

// The frame sequence of a sprite: frames of one texture shown in order, each for its own duration.
struct SpriteAnimation2D {
    // The most frames that a grid of a texture gives.
    static constexpr std::int64_t kMaxGridFrames = 65536;

    // A grid with ticks per frame counts fixed steps instead of seconds.
    struct GridOptions {
        math::Vec2 frameSize{};
        std::vector<int> cells{};
        float framesPerSecond = 10.0F;
        std::uint32_t ticksPerFrame = 0;
        animation::Loop loop = animation::Loop::Loop;
        math::Vec2 margin{};
        math::Vec2 spacing{};
    };

    graphics::Texture texture{};
    std::vector<SpriteFrame2D> frames{};
    animation::Loop loop = animation::Loop::Loop;

    // Cuts equally sized cells numbered from zero, left to right and top to bottom. An empty cell list uses every cell of the texture.
    [[nodiscard]] static SpriteAnimation2D fromGrid(graphics::Texture image, const GridOptions& options);

    // An animation counts ticks when its frames last whole fixed steps, and seconds otherwise. Throws `std::invalid_argument` when some frames count ticks and others seconds, or a frame lasts no time.
    void validate() const;
    [[nodiscard]] bool countsTicks() const noexcept {
        return !frames.empty() && frames.front().ticks > 0;
    }

    // Adds a named event to a frame counted from zero. Throws `std::out_of_range` for a frame the animation lacks.
    void addEvent(std::size_t frame, std::string name);

    // Times are in seconds, or in ticks for an animation that counts them. The time of an animation that loops grows for as long as it plays, so it takes a `double`, which still tells the frames apart after years.
    [[nodiscard]] float getLength(std::size_t frame) const noexcept;
    [[nodiscard]] double getDuration() const noexcept;

    // Returns the length of one full pass, which on ping-pong animations covers the way forward and the way back.
    [[nodiscard]] double getCycleDuration() const noexcept;

    // Returns the frame index shown after the given time, following the loop mode.
    [[nodiscard]] std::size_t frameAt(double time) const noexcept;

    // The next change of the frame shown: when it happens and the frame it shows.
    struct Change {
        double time = 0.0;
        std::size_t frame = 0;
    };

    // Returns the first change after the given time, at infinity once a one-shot animation shows its last frame for good.
    [[nodiscard]] Change getNextChange(double time) const noexcept;
};

} // namespace haylen::animation2d
