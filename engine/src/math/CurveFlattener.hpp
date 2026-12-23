#pragma once

#include <vector>

#include "haylen/math/Vec2.hpp"

namespace haylen::math {

// Turns the curves of outlines into lines that stray from them by at most a tolerance, for the paths of 2D, the outlines of glyphs and the shapes of vector images alike.
class CurveFlattener final {
  public:
    // The most lines that one curve becomes, which bounds the memory that a tolerance asks for.
    static constexpr int kMaxSteps = 1024;

    // Appends the points of a curve after its start, the last one exactly its end, and leaves out a point equal to the one before it.
    static void appendQuadratic(Vec2 start, Vec2 control, Vec2 end, float tolerance, std::vector<Vec2>& points);
    static void appendCubic(Vec2 start, Vec2 first, Vec2 second, Vec2 end, float tolerance, std::vector<Vec2>& points);

    // Returns a count of steps from 1 to `kMaxSteps`, which a count that is not a number takes too.
    [[nodiscard]] static int getSteps(float count) noexcept;

  private:
    static void append(Vec2 point, std::vector<Vec2>& points);
};

} // namespace haylen::math
