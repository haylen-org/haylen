#pragma once

#include <cmath>

namespace haylen::math {

// The test of a singular matrix that `Mat3`, `Mat4` and `Transform2D` share.
class MatrixHelper final {
  public:
    // The smallest ratio of the determinant to the product of the lengths of the columns, or of the rows, of an invertible matrix. The ratio is one for sides that stand at right angles and falls toward zero as they lean onto each other, so the test ignores the scale of the matrix.
    static constexpr float kSingularRatio = 1e-6F;

    // Whether the sides of a matrix, its columns or its rows, stand apart. A turn before an uneven scale, as the matrix of a long thin shadow map holds, leaves the rows at right angles and brings the columns close, and a turn after it does the opposite, so a matrix is singular only when neither its columns nor its rows stand apart.
    [[nodiscard]] static bool standApart(float determinant, float lengths) noexcept {
        if (!std::isfinite(determinant) || !std::isfinite(lengths) || lengths == 0.0F) {
            return false;
        }

        return std::fabs(determinant) > kSingularRatio * lengths;
    }
};

} // namespace haylen::math
