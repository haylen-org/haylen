#pragma once

#include <cstddef>
#include <vector>

#include "haylen/2d/graphics/DrawOrder2D.hpp"
#include "haylen/2d/particles/Ribbon2D.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/EasingCurve.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {
class Renderer2D;
}

namespace haylen::particles2d {

// A ribbon that follows a moving point, such as a blade tip, a projectile or a streamer. It adds a point whenever its position moves `minDistance` away from the last one and drops the points older than its lifetime, and its width and colors go from the head to the tail. A trail that stops emitting keeps fading until its last point expires, and one that emits again starts a band of its own where it is then, beside what still fades.
class Trail2D final {
  public:
    struct Options {
        float lifetime = 0.4F;
        float minDistance = 4.0F;
        std::size_t maxPoints = 64;

        // The width at the head and at the end of the life, which the curve eases between.
        float widthStart = 12.0F;
        float widthEnd = 0.0F;
        math::EasingCurve widthCurve{};

        // The colors over the life of a point, spread evenly, or each at its time of `colorTimes` from 0 to 1, in growing order.
        std::vector<math::Color> colors{math::Color::white(), math::Color::transparent()};
        std::vector<float> colorTimes{};

        graphics::Texture texture{};
        graphics2d::DrawOrder2D order{};
    };

    explicit Trail2D(Options settings);

    void update(float deltaSeconds);
    void draw(graphics2d::Renderer2D& renderer) const;
    void clear() noexcept;

    [[nodiscard]] std::size_t getCount() const noexcept {
        return points.size();
    }
    [[nodiscard]] bool isAlive() const noexcept {
        return emits || !points.empty();
    }
    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }
    void setOptions(Options value);

    // Moves the trail without a band over the way, as a jump to another place: the points it left keep fading where they are, and a band of its own starts at the position.
    void teleport(math::Vec2 value) noexcept;

    // Whether the trail adds points, while the points it left keep fading. A trail that emits again never joins its new points to those of before.
    [[nodiscard]] bool isEmitting() const noexcept {
        return emits;
    }
    void setEmitting(bool value) noexcept;

    math::Vec2 position{};

  private:
    // A point with its age in seconds and whether a band starts at it, which nothing joins to the older points.
    struct Point {
        math::Vec2 position{};
        float age = 0.0F;
        bool starts = false;
    };

    static constexpr std::size_t kMaxPoints = 4096;

    static void validate(const Options& settings);

    // Draws the band that the line holds and starts the next one.
    void drawLine(graphics2d::Renderer2D& renderer) const;

    Options options;
    bool emits = true;

    // Whether the next point starts a band of its own.
    bool lifted = false;

    // The points of the ribbon from the oldest to the newest.
    std::vector<Point> points;
    mutable std::vector<math::Vec2> line;
    mutable std::vector<float> places;
    mutable Ribbon2D ribbon;
};

} // namespace haylen::particles2d
