#pragma once

#include <array>
#include <optional>

#include "3d/graphics/DrawBinder3D.hpp"
#include "3d/graphics/MaskDrawer3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/SurfaceDrawer3D.hpp"
#include "3d/graphics/SurfaceVariants3D.hpp"
#include "3d/graphics/ViewSight3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/DebugView3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::graphics3d {

// Draws a view as one of the values that its surfaces are made of.
class DebugViewDrawer3D final {
  public:
    // The parts that this one reads.
    struct Parts {
        RendererState3D& shared;
        SurfaceVariants3D& variants;
        const DrawBinder3D& binder;
        MaskDrawer3D& maskDrawer;
        SurfaceDrawer3D& surfaceDrawer;
    };

    explicit DebugViewDrawer3D(const Parts& parts) noexcept : shared(parts.shared), variants(parts.variants), binder(parts.binder), maskDrawer(parts.maskDrawer), surfaceDrawer(parts.surfaceDrawer) {}

    [[nodiscard]] DebugView3D findDebugView(const ViewSight3D& sight) const noexcept;
    void checkDebugView(DebugView3D value) const;
    static void takeDebugCamera(Camera3D& target, const Camera3D& given);
    void prepareDebugView(ViewState3D& view);
    void drawDebugView(ViewState3D& view);
    void drawDebugValues(const ViewState3D& view, gpu::Device::Image values);

  private:
    // The block of `inspect3d`, whose shader describes its numbers.
    struct DebugViewBlock {
        std::array<float, 4> settings{};
        std::array<float, 4> range{};
        std::array<float, 4> splits{};
        std::array<float, 4> size{};
        std::array<float, 4> offsets{};
        std::array<float, 4> depth{};
    };

    // The tops of the scales of the debug views: the surfaces over a pixel, the lights that reach it and the pixels that it moves in a frame, and the distance in meters that stands for a far plane without an end.
    static constexpr float kDebugLayers = 8.0F;
    static constexpr float kDebugLights = 16.0F;
    static constexpr float kDebugMotion = 16.0F;
    static constexpr float kDebugFarthest = 1000.0F;

    void drawDebugMask(ViewState3D& view);

    RendererState3D& shared;
    SurfaceVariants3D& variants;
    const DrawBinder3D& binder;
    MaskDrawer3D& maskDrawer;
    SurfaceDrawer3D& surfaceDrawer;

    // The shader of the debug views.
    std::optional<graphics::Shader> debugViewShader;
};

} // namespace haylen::graphics3d
