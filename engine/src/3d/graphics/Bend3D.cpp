#include "haylen/3d/graphics/Bend3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <vector>

#include "haylen/math/CurveFrame3D.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::graphics3d {

math::Box3D Bend3D::write(Material3D& material, const math::Box3D& box, const math::Spline3D& curve, const MeshTools3D::BendOptions& options) {
    const graphics::Shader& shader = material.getOptions().shader;
    if (!shader.isValid() || shader.findUniform("bend_place") == nullptr || shader.findUniform("bend_before") == nullptr || shader.findUniform("bend_points") == nullptr || shader.findUniform("bend_turns") == nullptr) {
        throw std::invalid_argument("Only a material whose surface shader bends along a curve takes a bend, such as the surface shader \"bend\" of \"graphics3d.surfaceShader\".");
    }

    if (!box.min.isFinite() || !box.max.isFinite() || !std::isfinite(options.offset)) {
        throw std::invalid_argument("A bend needs a mesh whose box is finite and a finite offset along the curve.");
    }

    // Each turn takes the sign that lies nearer to the turn before it, so the shader blends the two the short way.
    const std::vector<math::CurveFrame3D> frames = curve.getFrames(kFrames);
    std::array<float, kFrames * 4> points{};
    std::array<float, kFrames * 4> turns{};
    math::Quat last = math::Quat::identity();
    for (std::size_t index = 0; index < kFrames; ++index) {
        const math::CurveFrame3D& frame = frames[index];
        const math::Quat turn = math::Quat::fromMatrix(math::Mat3::fromColumns(frame.binormal, frame.normal, -frame.tangent));
        const float side = index > 0 && turn.x * last.x + turn.y * last.y + turn.z * last.z + turn.w * last.w < 0.0F ? -1.0F : 1.0F;
        last = {turn.x * side, turn.y * side, turn.z * side, turn.w * side};
        std::ranges::copy(std::array{frame.position.x, frame.position.y, frame.position.z}, points.begin() + static_cast<std::ptrdiff_t>(index) * 4);
        std::ranges::copy(std::array{last.x, last.y, last.z, last.w}, turns.begin() + static_cast<std::ptrdiff_t>(index) * 4);
    }

    // The front of a stretched mesh lies at the offset, and a mesh that keeps its length counts from its own origin.
    const float length = curve.getLength();
    const float depth = box.max.z - box.min.z;
    const float front = options.stretch ? box.max.z : 0.0F;
    const float scale = options.stretch && depth > 0.0F ? (length - options.offset) / depth : 1.0F;
    const std::vector<float> written = material.get("bend_place");
    const bool moves = written[3] > 0.0F;
    const float closed = curve.isClosed() ? 1.0F : 0.0F;
    material.set("bend_before", moves ? std::array{written[0], written[1], written[2], closed} : std::array{front, scale, options.offset, closed});
    material.set("bend_place", std::array{front, scale, options.offset, length});
    material.set("bend_points", points);
    material.set("bend_turns", turns);

    // The mesh stays within its reach of the points of the curve and of the straight ends that it goes past, and half a step covers the bulge between two points.
    const float start = options.offset + (front - box.max.z) * scale;
    const float end = options.offset + (front - box.min.z) * scale;
    std::vector<math::Vec3> spots;
    for (const math::CurveFrame3D& frame : frames) {
        spots.push_back(frame.position);
    }

    if (!curve.isClosed()) {
        spots.push_back(frames.front().position + frames.front().tangent * std::min({start, end, 0.0F}));
        spots.push_back(frames.back().position + frames.back().tangent * std::max({start - length, end - length, 0.0F}));
    }

    const float across = std::max(std::abs(box.min.x), std::abs(box.max.x));
    const float up = std::max(std::abs(box.min.y), std::abs(box.max.y));
    return math::Box3D::bounds(spots).expanded(std::sqrt(across * across + up * up) + length / static_cast<float>(kFrames - 1) * 0.5F);
}

} // namespace haylen::graphics3d
