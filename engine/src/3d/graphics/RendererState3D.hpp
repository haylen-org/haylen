#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "3d/graphics/AppliedState3D.hpp"
#include "3d/graphics/Degradations3D.hpp"
#include "3d/graphics/DeviceSupport3D.hpp"
#include "3d/graphics/DrawItem3D.hpp"
#include "3d/graphics/RecordStream3D.hpp"
#include "3d/graphics/ShadowPlanner3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "3d/graphics/WorldBuffer3D.hpp"
#include "haylen/3d/graphics/DebugView3D.hpp"
#include "haylen/3d/graphics/DepthConvention3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/Parameters3D.hpp"
#include "haylen/3d/graphics/Quality3D.hpp"
#include "haylen/3d/graphics/QualityAdaptation3D.hpp"
#include "haylen/3d/graphics/RenderSettings3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/PipelineWaits.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

// What every part of the 3D renderer shares: the device with what it lets the views do, the numbers of the frame that the app and the 3D plugin set, the views of the frame, and what the frame counts.
struct RendererState3D {
    // A change of the quality that waits: the quality, the callback and its owner, whether a frame named the views of the app since, and the programs of those that prepare or prepared for it.
    struct QualityChange {
        Quality3D value{};
        Renderer3D::QualityCallback done{};
        core::Lifetime owner{};
        bool collected = false;
        std::vector<std::uint64_t> programs{};
    };

    // The capture that draws: its number, the number of the tile that it draws, which the view of that tile holds too, and the time that the shader of the sky and the wind of the clouds read in every tile, since the world runs on between them.
    struct CapturedSky {
        std::uint64_t id = 0;
        std::uint64_t tile = 0;
        std::optional<double> time{};
    };

    RendererState3D(graphics::Device& graphics, core::JobSystem& workers, graphics::FrameComposer& frames, const Shaders3D& packages, const RenderSettings3D& settings);

    [[nodiscard]] const Mesh3D& getDrawMesh(const RenderWorld3D::Instances& instances, const DrawItem3D& draw) const noexcept;

    [[nodiscard]] std::array<float, 4> getRay(const std::array<float, 16>& viewProjection) const;
    bool foldTexture(std::uint64_t& digest, const graphics::Texture& texture) const;
    [[nodiscard]] bool waitsForPipeline(gpu::Device::Pipeline pipeline);
    [[nodiscard]] math::Rect2D getDestination(std::size_t destination) const;

    // The quality that the shadows of a view are planned with, which is the one that waits for a view that prepares.
    [[nodiscard]] const Quality3D& getPlannedQuality(const ViewState3D& view) const noexcept;
    [[nodiscard]] ShadowPlanner3D::Shares getShadowShares(const ViewState3D& view) const noexcept;
    [[nodiscard]] graphics::GpuObject<gpu::Device::Image> makeStepImage(const ViewState3D& view, int width, int height, gpu::Device::PixelFormat format, std::string_view label);
    [[nodiscard]] const RecordStream3D& getStream(const ViewState3D& view) const noexcept;
    [[nodiscard]] float getViewPixelsPerPoint(const ViewState3D& view) const noexcept;
    [[nodiscard]] gpu::Device::ColorAttachment getViewColor(const ViewState3D& view, bool first, bool last, bool resolves) const;
    [[nodiscard]] gpu::Device::DepthStencilAttachment getViewDepth(const ViewState3D& view, bool first, bool last) const;
    void prepareScreenTexels();

    // Runs the drawing with the entries that it adds going into the target. The capture closes when the drawing throws too, so what the frame draws after a view that failed lands where it belongs.
    template <typename Work> void captureInto(const graphics::RenderTarget& target, math::Color clear, const Work& work) {
        composer.beginCapture(target, clear);
        try {
            work();
        } catch (...) {
            composer.endCapture();
            throw;
        }

        composer.endCapture();
    }

    // Whether a view shows clouds with a body on a device that marches through them.
    [[nodiscard]] bool asksForCloudVolume(const ViewState3D& view) const noexcept;
    [[nodiscard]] ViewEffect3D::Reconstruction makeReconstruction(const ViewState3D& view) const noexcept;
    [[nodiscard]] std::span<const ViewEffect3D::Eye> makeEyes(const ViewState3D& view, bool steady, std::array<ViewEffect3D::Eye, gpu::Device::kMultiviewViews>& eyes) const noexcept;
    [[nodiscard]] std::span<const ViewEffect3D::Eye> makePreviousEyes(const ViewState3D& view, std::array<ViewEffect3D::Eye, gpu::Device::kMultiviewViews>& eyes) const noexcept;
    void applyStencilReference(const ViewState3D& view, const DrawItem3D& draw, const Material3D& material, AppliedState3D& applied);
    void applyStencilReference(std::uint8_t reference, AppliedState3D& applied);
    [[nodiscard]] math::Mat4 getSkyToWorld(const ViewState3D& view) const;
    [[nodiscard]] math::Mat4 getSkyToWorld(const math::Mat4& projection, const math::Mat4& viewMatrix) const;

    graphics::Device& device;
    core::JobSystem& jobs;
    graphics::FrameComposer& composer;
    graphics::PipelineWaits& pipelineWaits;
    const Shaders3D& shaders;
    const std::uint32_t lightBudget;

    // The quality of the views, how often it changed, and the change that waits.
    Quality3D quality;
    std::uint64_t qualityVersion = 0;
    std::optional<QualityChange> qualityChange;
    DepthConvention3D depth;

    // What the device lets the views do, which they draw by and the capabilities answer with.
    DeviceSupport3D deviceSupport;

    // The cells that the programs of a view without a grid of its fog bind and never read, on a device whose stages read storage buffers.
    graphics::Buffer noFogCells;
    float frameSeconds = 0.0F;

    // The seconds of the frames so far, which the pulses of outlines follow.
    double elapsedSeconds = 0.0;
    bool reducedMotion = false;
    QualityAdaptation3D adaptation;
    std::optional<gpu::Device::GpuFrameTime> gpuTime;
    double frameInterval = 0.0;
    Parameters3D parameters;

    // The parameters of the scene without its wind, which the views of impostors draw with, so a tree bakes as it stands in still air.
    Parameters3D stillParameters;
    float pixelsPerPoint = 1.0F;
    float screenHeadroom = 1.0F;
    graphics::Texture::ColorSpace screenColorSpace = graphics::Texture::ColorSpace::Srgb;

    // The count of the frames, which starts at 1.
    std::uint64_t frame = 0;

    // What the views of the frame draw with less than the app asked for.
    Degradations3D degradations;
    graphics::GpuObject<gpu::Device::Image> blackTexel;
    graphics::GpuObject<gpu::Device::Image> blackLayers;
    graphics::GpuObject<gpu::Device::Image> whiteTexel;
    graphics::GpuObject<gpu::Device::Image> whiteLayers;
    gpu::Device::Sampler linearSampler{};
    std::vector<ViewState3D> views;
    std::size_t viewCount = 0;

    // The mesh of the quads that the faces of the caps of every view draw, each a submesh.
    Mesh3D capMesh;
    std::vector<WorldBuffer3D> buffers;

    // The debug view of every camera that names none.
    DebugView3D debugView = DebugView3D::None;
    bool drawing = false;

    // Whether the shader packages of 3D finished reading, and whether a view or a capture of this frame waited for them.
    bool shadersRead = false;
    Renderer3D::Stats stats;

    // The numbers that stand for the views of captures, picks and preparations, each taken once.
    std::uint64_t captureNumber = 0;
    CapturedSky capturedSky;
};

} // namespace haylen::graphics3d
