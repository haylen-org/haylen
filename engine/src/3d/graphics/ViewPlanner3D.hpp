#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>

#include "3d/graphics/AnchorProbes3D.hpp"
#include "3d/graphics/CameraChecks3D.hpp"
#include "3d/graphics/DebugViewDrawer3D.hpp"
#include "3d/graphics/PostChain3D.hpp"
#include "3d/graphics/RendererExtensions3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/SkyLights3D.hpp"
#include "3d/graphics/ViewImages3D.hpp"
#include "3d/graphics/ViewPaths3D.hpp"
#include "3d/graphics/ViewReadiness3D.hpp"
#include "3d/graphics/ViewSight3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics3d {

// Adds a view to the frame, with everything that follows from its camera, its world and its destination.
class ViewPlanner3D final {
  public:
    // Where a view of a camera lands in the destination: the area that its viewport covers, its size in whole pixels, and the format and the samples of its image.
    struct Placement {
        math::Rect2D area;
        math::Vec2 size;
        gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba16Float;
        int samples = 1;
    };

    // The parts that this one reads.
    struct Parts {
        RendererState3D& shared;
        AnchorProbes3D& anchors;
        const RendererExtensions3D& extensions;
        ViewImages3D& viewImages;
        SkyLights3D& skyLights;
        PostChain3D& postChain;
        ViewPaths3D& viewPaths;
        const DebugViewDrawer3D& debugViewDrawer;
        CameraChecks3D& cameraChecks;
        ViewReadiness3D& readiness;
    };

    explicit ViewPlanner3D(const Parts& parts) noexcept : shared(parts.shared), anchors(parts.anchors), extensions(parts.extensions), viewImages(parts.viewImages), skyLights(parts.skyLights), postChain(parts.postChain), viewPaths(parts.viewPaths), debugViewDrawer(parts.debugViewDrawer), cameraChecks(parts.cameraChecks), readiness(parts.readiness) {}

    [[nodiscard]] std::size_t addView(const std::shared_ptr<RenderWorld3D>& world, const ViewSight3D& sight, const math::Rect2D& destination, int samples, gpu::Device::PixelFormat format);

    [[nodiscard]] std::optional<Placement> placeView(const Camera3D& camera, const math::Rect2D& destination);

  private:
    // The step of the turn of the noise of hashed alpha from one frame to the next, in steps of 1 over `ViewEffect3D::kNoiseFrames`, an odd number near that count times the fraction of the golden ratio. The frames of a turn thus take each of that many evenly spaced turns once, so every pixel of a view whose antialiasing gathers those frames meets every threshold of its noise once and averages into its alpha, the first frames already spread over 0 to 1, and the frames of each offset of the jitter spread too.
    static constexpr std::uint64_t kAlphaNoiseStride = 39;

    RendererState3D& shared;
    AnchorProbes3D& anchors;
    const RendererExtensions3D& extensions;
    ViewImages3D& viewImages;
    SkyLights3D& skyLights;
    PostChain3D& postChain;
    ViewPaths3D& viewPaths;
    const DebugViewDrawer3D& debugViewDrawer;
    CameraChecks3D& cameraChecks;
    ViewReadiness3D& readiness;
    bool prepassNoted = false;
};

} // namespace haylen::graphics3d
