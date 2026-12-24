#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "3d/graphics/CameraChecks3D.hpp"
#include "3d/graphics/PostChain3D.hpp"
#include "3d/graphics/RendererExtensions3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/ViewPlanner3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/graphics/FrameSource.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

// Draws captures in tiles, panoramas and skies, and hands over their images.
class ViewCaptures3D final {
  public:
    // The core of a tile of a capture in the pixels of its image, and the part of the image with its guard band that draws it.
    struct CaptureTile {
        math::Rect2D core{};
        math::Rect2D part{};
    };

    enum class CaptureStep : std::uint8_t {
        Measure,
        Drawing,
        Read,
        Reading,
    };

    // A sky that waits or draws: the world it draws, the camera of its faces, the environment that takes them, the side of a face, the callback and its owner, with the images of its faces and how many of them the last frame drew whole.
    struct SkyJob {
        std::shared_ptr<RenderWorld3D> world{};
        Camera3D camera{};
        math::DVec3 origin{};
        lighting3d::Environment3D environment;
        int resolution = 1;
        Renderer3D::SkyCallback done{};
        core::Lifetime owner{};
        std::array<graphics::RenderTarget, 6> targets{};
        std::size_t drawn = 0;
    };

    // A capture that waits or draws: what it draws, the size of its image, the resolution scale and the reach of its tiles, the tiles of the image in pixels, the core of each tile and the part with its guard band, the tile it draws, the step it takes, whether its camera adapts its exposure, its number, the number of the tile that draws and its frames so far, the target of the tile or of the view of the whole image, the exposure that the tiles read, the image it fills, what it changed, the callback that takes the image and its owner.
    struct CaptureJob {
        std::shared_ptr<RenderWorld3D> world{};
        Camera3D camera{};
        math::DVec3 origin{};
        int width = 1;
        int height = 1;
        float scale = 1.0F;
        int reach = 0;
        std::vector<CaptureTile> tiles{};
        std::size_t tile = 0;
        CaptureStep step = CaptureStep::Drawing;
        bool adapts = false;
        std::uint64_t id = 0;
        std::uint64_t number = 0;
        std::uint64_t frames = 0;

        // The frames of the tile in which its path traced image began over.
        std::uint64_t restarts = 0;
        graphics::RenderTarget target{};
        graphics::RenderTarget exposure{};
        graphics::Image image{};
        std::vector<std::string> changes{};
        Renderer3D::CaptureCallback done{};
        core::Lifetime owner{};
    };

    // The parts that this one reads.
    struct Parts {
        RendererState3D& shared;
        const RendererExtensions3D& extensions;
        const PostChain3D& postChain;
        CameraChecks3D& cameraChecks;
        ViewPlanner3D& viewPlanner;
    };

    explicit ViewCaptures3D(const Parts& parts) noexcept : shared(parts.shared), extensions(parts.extensions), postChain(parts.postChain), cameraChecks(parts.cameraChecks), viewPlanner(parts.viewPlanner) {}

    void forgetCaptures();
    void dropEndedCaptures();
    void finishSkyFace();
    void capture(std::shared_ptr<RenderWorld3D> world, const Camera3D& camera, const Renderer3D::CaptureOptions& options, Renderer3D::CaptureCallback done, core::Lifetime owner);
    void captureSky(std::shared_ptr<RenderWorld3D> world, const Camera3D& camera, lighting3d::Environment3D environment, const Renderer3D::SkyOptions& options, Renderer3D::SkyCallback done, core::Lifetime owner);
    void finishCaptureFrame(ViewState3D& view);
    void drawNextSky(graphics::FrameSource& source);
    void drawNextCapture(graphics::FrameSource& source);

    [[nodiscard]] const std::vector<CaptureJob>& getCaptures() const noexcept {
        return captures;
    }
    [[nodiscard]] const std::vector<SkyJob>& getSkies() const noexcept {
        return skies;
    }

  private:
    [[nodiscard]] std::vector<std::string> describeCapture(const CaptureJob& job, const Camera3D& camera) const;
    static void planCapture(CaptureJob& job, int tileSize);
    void drawCapture(CaptureJob& job, graphics::FrameSource& source);
    void readCapture(CaptureJob& job);
    void drawSkyFaces(SkyJob& job, graphics::FrameSource& source);
    static void giveSky(const SkyJob& job);

    RendererState3D& shared;
    const RendererExtensions3D& extensions;
    const PostChain3D& postChain;
    CameraChecks3D& cameraChecks;
    ViewPlanner3D& viewPlanner;

    // The captures and the skies, each in the order they were asked for.
    std::vector<CaptureJob> captures;
    std::vector<SkyJob> skies;
    core::LifetimeSource captureReads;
};

} // namespace haylen::graphics3d
