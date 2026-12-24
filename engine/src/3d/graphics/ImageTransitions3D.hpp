#pragma once

#include <array>
#include <cstddef>
#include <limits>
#include <memory>
#include <optional>
#include <vector>

#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/TargetDepth3D.hpp"
#include "3d/graphics/ViewOutput3D.hpp"
#include "3d/graphics/ViewPlanner3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/graphics/FramePass.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

// Joins the images of two scenes by their depths, and lays the image of an eye behind its lens.
class ImageTransitions3D final {
  public:
    // The block of an eye behind a lens of a phone viewer, whose rows `lens3d.glsl` describes.
    struct LensBlock {
        std::array<float, 4> display{};
        std::array<float, 4> image{};
        std::array<float, 4> lens{};
    };

    // An eye of the frame behind a lens of a phone viewer: its image, the half of the view that it covers, the scissor of the view, and its block.
    struct LensDraw {
        graphics::RenderTarget image{};
        math::Rect2D area;
        math::Rect2D scissor;
        LensBlock block{};
    };

    // A transition of the frame and the area of its destination that it covers.
    struct TransitionDraw {
        Renderer3D::Transition transition;
        math::Rect2D area;
    };

    // The entries of the frame in the upper half of their range name the transitions of the frame, in their order, and the ones below it name views.
    static constexpr std::size_t kTransitionEntry = std::numeric_limits<std::size_t>::max() / 2 + 1;

    // The entries in the upper half of those of the transitions name the eyes behind lenses of the frame, in their order.
    static constexpr std::size_t kLensEntry = kTransitionEntry + kTransitionEntry / 2;

    // The parts that this one reads.
    struct Parts {
        RendererState3D& shared;
        ViewOutput3D& viewOutput;
        TargetDepth3D& targetDepth;
        ViewPlanner3D& viewPlanner;
    };

    explicit ImageTransitions3D(const Parts& parts) noexcept : shared(parts.shared), viewOutput(parts.viewOutput), targetDepth(parts.targetDepth), viewPlanner(parts.viewPlanner) {}

    [[nodiscard]] std::size_t addTransition(const Renderer3D::Transition& transition);
    void endTransitions();
    void compositeTransition(const TransitionDraw& draw, const graphics::FramePass& pass);
    void drawLenses(Renderer3D& renderer, const std::shared_ptr<RenderWorld3D>& world, const Camera3D& camera, const ViewPlanner3D::Placement& placed, const math::Rect2D& destination, const Renderer3D::ViewOptions& options);
    void compositeLens(const LensDraw& draw, const graphics::FramePass& pass);

    [[nodiscard]] const std::vector<TransitionDraw>& getTransitions() const noexcept {
        return transitions;
    }
    [[nodiscard]] const std::vector<LensDraw>& getLenses() const noexcept {
        return lenses;
    }

  private:
    // The block of a scene transition of 3D, whose rows `transition3d.glsl` describes.
    struct TransitionBlock {
        std::array<float, 4> settings{};
        std::array<float, 4> color{};
        TargetDepth3D::TransitionImageRows outgoing{};
        TargetDepth3D::TransitionImageRows incoming{};
    };

    // The share of the depth of a scene that the soft edge of a scene transition of 3D spans.
    static constexpr float kTransitionEdge = 0.06F;

    void drawLens(Renderer3D& renderer, const std::shared_ptr<RenderWorld3D>& world, const Camera3D& camera, Camera3D::Eye eye, const ViewPlanner3D::Placement& placed, LensDraw draw, const Renderer3D::ViewOptions& options);
    [[nodiscard]] static std::array<float, 4> makeTangents(const Camera3D::Edges& edges) noexcept;

    RendererState3D& shared;
    ViewOutput3D& viewOutput;
    TargetDepth3D& targetDepth;
    ViewPlanner3D& viewPlanner;
    std::optional<graphics::Shader> transitionShader;
    std::vector<TransitionDraw> transitions;

    // The images of the eyes behind lenses, in the order that the frame draws them, which keep their size from frame to frame.
    std::optional<graphics::Shader> lensShader;
    std::vector<LensDraw> lenses;
    std::vector<graphics::RenderTarget> lensImages;
};

} // namespace haylen::graphics3d
