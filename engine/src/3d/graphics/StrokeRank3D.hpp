#pragma once

#include <limits>

namespace haylen::graphics3d {

// Which of the pieces along a ray it meets, those of lines, points and point clouds alike: among the pieces under the ray itself the nearest one, and otherwise the one that the ray misses by the smallest share of what it may.
class StrokeRank3D final {
  public:
    // Whether a piece at a distance along the ray wins over those before it, by how far the ray misses its middle, half the width that draws there, and that width with the thresholds of the ray, which the miss never exceeds.
    [[nodiscard]] bool take(float distance, float miss, float drawn, float allowed) noexcept {
        const bool under = miss <= drawn;
        const float rank = under ? distance : miss / allowed;
        if (direct != under ? direct : rank >= closest) {
            return false;
        }

        direct = under;
        closest = rank;
        return true;
    }

  private:
    bool direct = false;
    float closest = std::numeric_limits<float>::infinity();
};

} // namespace haylen::graphics3d
