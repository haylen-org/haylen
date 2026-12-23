#pragma once

#include <vector>

#include "haylen/math/Vec2.hpp"

namespace haylen::text {

struct Layout;

// Turns laid out text into the outlines of its letters, such as for the letters of a sign that a 3D mesh extrudes, a path that a pen draws or a shape that physics falls on.
class Outlines final {
  public:
    // Returns the shape that the ink of the text covers in the units of the layout, with y pointing down: the letters with their synthetic bold and slant, the underlines, the strikes and the rules, joined into outlines that never cross, whose holes wind the other way. Letters that overlap, as those of a script that joins them do, become one outline. The curves stray from the font by at most the tolerance in the units of the layout, or by a two hundredth of the size of each letter for 0. Glyphs that draw in their own colors, such as emoji, inline images and the backgrounds leave no outline. Throws `std::invalid_argument` for a tolerance that is negative or not finite and for text of a bitmap font, whose images hold no outlines.
    [[nodiscard]] static std::vector<std::vector<math::Vec2>> make(const Layout& layout, float tolerance = 0.0F);

  private:
    // The size in pixels that the smallest letters take at least while the outlines join, so the joining keeps their detail.
    static constexpr float kJoiningSize = 256.0F;
    static constexpr float kToleranceShare = 0.005F;

    // Appends an outline swept to both sides by a synthetic bold along the baseline: the outline at both ends of the sweep and the slanted boxes that its lines cross on the way.
    static void appendSwept(const std::vector<math::Vec2>& outline, float weight, std::vector<std::vector<math::Vec2>>& swept);
};

} // namespace haylen::text
