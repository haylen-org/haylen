#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// Moves the edges of a closed outline out or in by the same distance, each along its normal, as the edge of a border does. The corners follow the edges they join, an edge that shrinks to nothing on the way joins its corners into one, and the front stops where it would meet itself or close, so an arc whose radius the distance passes becomes a sharp corner and nothing ever folds over. The storage stays, so a front that starts again allocates nothing once it has grown.
class OutlineFront2D final {
  public:
    enum class Side : std::uint8_t {
        Outside,
        Inside,
    };

    // Places the front on an outline of three points or more that runs clockwise as the screen shows it, where `normals` holds the unit normal, pointing out of the outline, of the edge that starts at each point. Points may repeat, such as the points of a sharp corner that rounds as it moves, whose edges without a length turn from one normal to the next.
    void start(std::span<const math::Vec2> points, std::span<const math::Vec2> normals, Side side);

    // Moves the front on to a distance from the outline, or to the farthest one it reaches, and returns where it stands. A distance behind the front leaves it there.
    float advance(float distance);

    // Returns where the front holds a point of the outline.
    [[nodiscard]] math::Vec2 getPosition(std::size_t point) noexcept;

    // Replaces the list with the points of the outline that still stand for a corner of the front, in their order.
    void collectCorners(std::vector<std::uint32_t>& corners) const;

  private:
    // The slowest closing of two edges that still moves the corner between them, as one plus the cosine between their normals. A corner between edges that run closer to each other's opposite would leave at once.
    static constexpr float kLeastOpening = 1.0e-4F;

    // A corner of the front and the edge that starts at it. The corner lies at `origin + velocity * distance`, and one that joined another names it.
    struct Corner {
        math::Vec2 origin{};
        math::Vec2 velocity{};
        math::Vec2 normal{};
        std::uint32_t previous = 0;
        std::uint32_t next = 0;
        std::uint32_t joined = 0;
        std::uint32_t version = 0;
    };

    // The distance at which the edge that starts at a corner shrinks to nothing, for the version of the corner it was measured at.
    struct Closing {
        float distance = 0.0F;
        std::uint32_t corner = 0;
        std::uint32_t version = 0;
    };

    // Points the corner along the edges it joins, and stops the front when they close on each other.
    void aim(std::uint32_t corner, math::Vec2 position);
    void measureClosing(std::uint32_t corner);
    void join(std::uint32_t corner);

    // Finds the first distance at which a corner that points against the way of the front meets an edge that is not its own.
    void findMeeting();

    std::vector<Corner> corners;
    std::vector<Closing> closings;
    float direction = 1.0F;
    float current = 0.0F;
    float limit = 0.0F;
    std::uint32_t head = 0;
    std::uint32_t alive = 0;
};

} // namespace haylen::graphics2d
