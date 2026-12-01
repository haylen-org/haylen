#pragma once

#include <box2d/box2d.h>

#include <cstdint>
#include <optional>
#include <vector>

#include "haylen/2d/physics/Sight2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// The queries of Box2D that the senses of a 2D world make in world units, which only read the world, so the threads of a step make them side by side.
class SenseQueries2D final {
  public:
    // Fills `found` with each body other than `self` that has a shape whose category shares a bit with the mask and whose bounds reach within `reach` of the center, with the middle of its bounds and the category of the first such shape.
    static void findBodies(b2WorldId world, float scale, math::Vec2 center, float reach, std::uint64_t mask, std::uint64_t self, std::vector<Sight2D::Candidate>& found);

    // Returns the body of the first shape on the line from `from` to `to` whose category shares a bit with the mask, other than the shapes of the two bodies it skips, or nothing.
    [[nodiscard]] static std::optional<std::uint64_t> castRay(b2WorldId world, float scale, math::Vec2 from, math::Vec2 to, std::uint64_t mask, std::uint64_t skipped, std::uint64_t alsoSkipped);

    // The category of the first shape of a body, or 0 for a body without shapes.
    [[nodiscard]] static std::uint64_t getCategory(std::uint64_t body);

  private:
    struct Gather {
        float scale = 1.0F;
        std::uint64_t self = 0;
        std::vector<Sight2D::Candidate>* found = nullptr;
    };

    struct Closest {
        std::uint64_t skipped = 0;
        std::uint64_t alsoSkipped = 0;
        std::optional<std::uint64_t> body{};
    };

    static bool collect(b2ShapeId shape, void* context);
    static float clip(b2ShapeId shape, b2Pos point, b2Vec2 normal, float fraction, void* context);
};

} // namespace haylen::physics2d
