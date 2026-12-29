#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "haylen/core/Variant.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {

// A shape that a tween property follows instead of a straight line between its start and end values. The jumps, paths and Bézier curves move a `Vec2` or a `Vec3`, and the points of one that moves a `Vec2` leave `z` at 0. The end value of the property is the destination of jumps, paths and Bézier curves, the strength of shakes and punches, and the hidden value of blinks, which all come back to the start.
class TweenMotion final {
  public:
    // The shape of a motion of a plugin or an app, which a motion registry makes for each value that follows it.
    class Shape {
      public:
        virtual ~Shape() = default;

        [[nodiscard]] virtual Variant evaluate(const Variant& from, const Variant& to, float progress) const = 0;
        [[nodiscard]] virtual float getDistance(const Variant& from, const Variant& to) const = 0;
    };

    // How a path runs through its waypoints: along a Catmull-Rom spline that passes through every one or along straight lines, and whether it returns to the start.
    struct Path {
        bool curved = true;
        bool closed = false;
    };

    // How often a shake turns, how far the angle of each turn of a vector strays, in radians from 0 to pi, and the seed that makes its pattern repeatable.
    struct Shake {
        int vibrato = 10;
        float randomness = math::Math::kHalfPi;
        std::uint32_t seed = 1;
    };

    // How often a punch swings, and how far it swings past the start on the way back, from 0 to 1.
    struct Punch {
        int vibrato = 10;
        float elasticity = 1.0F;
    };

    // Makes the given number of jumps on the way to the end, each rising `power` units toward up, which is negative y for a `Vec2` on screen and positive y for a `Vec3`.
    [[nodiscard]] static std::shared_ptr<TweenMotion> jump(float power, int jumps);

    // Travels through the waypoints at constant speed, starting from the start value and ending at the end value, which must be the last waypoint.
    [[nodiscard]] static std::shared_ptr<TweenMotion> path(std::vector<math::Vec3> waypoints, const Path& options);

    // Follows a quadratic or cubic Bézier curve from the start to the end through one or two control points.
    [[nodiscard]] static std::shared_ptr<TweenMotion> bezier(std::vector<math::Vec3> controls);

    // Shakes around the start value with a strength that fades out.
    [[nodiscard]] static std::shared_ptr<TweenMotion> shake(const Shake& options);

    // Springs toward the offset and back, fading out.
    [[nodiscard]] static std::shared_ptr<TweenMotion> punch(const Punch& options);

    // Switches between the start and the end value the given number of times and ends on the start value.
    [[nodiscard]] static std::shared_ptr<TweenMotion> blink(int times);

    // Returns the heading of a path motion for a rotation property that turns along it, the angle in radians of a path of `Vec2` and the rotation that looks along a path of `Vec3` with its up toward positive y. The path must belong to a property of the same tween that begins first.
    [[nodiscard]] static std::shared_ptr<TweenMotion> orientation(std::shared_ptr<TweenMotion> followed);

    // Follows the shape of a motion that a plugin or an app added, such as a wobble of its own.
    [[nodiscard]] static std::shared_ptr<TweenMotion> custom(std::shared_ptr<Shape> shape);

    // Measures the geometry once the start and end values are known.
    void prepare(const Variant& from, const Variant& to);

    [[nodiscard]] Variant evaluate(const Variant& from, const Variant& to, float progress) const;

    // Returns the length of the travel, which speed-based tweens divide by their speed.
    [[nodiscard]] float getDistance(const Variant& from, const Variant& to) const;

  private:
    enum class Kind : std::uint8_t {
        Jump,
        Path,
        Bezier,
        Shake,
        Punch,
        Blink,
        Orientation,
        Custom,
    };

    // Samples per path segment for the table that maps distance to position.
    static constexpr int kPathSamples = 16;

    explicit TweenMotion(Kind value) noexcept : kind(value) {}

    [[nodiscard]] static float hash(std::uint32_t key, std::uint32_t index) noexcept;
    [[nodiscard]] math::Vec3 pathPoint(float t) const noexcept;
    [[nodiscard]] math::Vec3 pathAt(float progress) const noexcept;
    [[nodiscard]] math::Vec3 pathDirection(float progress) const noexcept;
    [[nodiscard]] Variant shakeOffsetAt(const Variant& strength, int index) const;
    [[nodiscard]] Variant shakeOffset(const Variant& strength, float progress) const;

    // The shapes compute in three dimensions, where a `Vec2` has no depth, and answer in the kind of the start value.
    [[nodiscard]] static math::Vec3 vector(const Variant& value);
    [[nodiscard]] static Variant likeStart(const Variant& from, math::Vec3 place);

    Kind kind;
    int count = 1;
    float amount = 0.0F;
    bool curvedPath = false;
    bool closedPath = false;
    std::uint32_t seed = 0;
    std::vector<math::Vec3> points;
    std::vector<math::Vec3> nodes;
    std::vector<float> lengths;
    std::shared_ptr<TweenMotion> source;
    std::shared_ptr<Shape> shape;
};

} // namespace haylen::core
