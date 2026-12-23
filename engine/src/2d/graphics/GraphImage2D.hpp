#pragma once

#include "2d/graphics/PassLayout2D.hpp"
#include "haylen/graphics/RenderGraph.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// An image of the render graph as the passes of 2D plan it: the version that the last pass over it draws, its size in pixels, and the format and the sample count that the pipelines of the draws into it take.
struct GraphImage2D {
    graphics::RenderGraph::Resource version{};
    int width = 0;
    int height = 0;
    PassLayout2D layout{};

    [[nodiscard]] bool isValid() const noexcept {
        return version.isValid();
    }
    [[nodiscard]] math::Vec2 getSize() const noexcept {
        return {static_cast<float>(width), static_cast<float>(height)};
    }
};

} // namespace haylen::graphics2d
