#pragma once

#include <array>
#include <optional>
#include <string_view>

#include "haylen/3d/graphics/Degradation3D.hpp"
#include "haylen/3d/graphics/Tier3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::graphics3d {

// What a device lets the 3D renderer do, worked out from the capabilities of the device alone: the tier, the formats of the images that views and shadows draw into, the samples of a pixel, and how each feature runs with the sentence that says why it draws with less. The renderer draws by it and answers with it, so what it tells an app is what a view draws.
class DeviceSupport3D final {
  public:
    using Kind = Degradation3D::Kind;
    using Support = ViewEffect3D::Support;

    // The samples of a pixel that a view asks for when its camera names none.
    static constexpr int kDefaultSamples = 4;

    // The features that depend on the device, in the order they are listed.
    static constexpr std::array kFeatures{Kind::ColorFormat, Kind::Environment, Kind::ReflectionProbes, Kind::LightProbeGrids, Kind::Samples, Kind::SampleResolve, Kind::Transparency, Kind::Transmission, Kind::TransmissionBlur, Kind::Stencil, Kind::Splats, Kind::Outlines, Kind::AutoExposure, Kind::Shadows, Kind::ShadowAtlas, Kind::ShadowEdges, Kind::ShadowFilter, Kind::ShadowTransmittance, Kind::ScreenShadows, Kind::Caustics, Kind::Anchors, Kind::SceneDepth, Kind::VariableRateShading, Kind::LightProbeGridRays, Kind::VolumetricFog, Kind::FogVolumes, Kind::PathTracing, Kind::VolumetricClouds};

    explicit DeviceSupport3D(const gpu::Device::Capabilities& device);

    [[nodiscard]] Tier3D getTier() const noexcept {
        return tier;
    }

    // The formats of the color and the depth of the views whose cameras name none.
    [[nodiscard]] gpu::Device::PixelFormat getColorFormat() const noexcept {
        return colorFormat;
    }
    [[nodiscard]] gpu::Device::PixelFormat getDepthFormat() const noexcept {
        return depthFormat;
    }

    // The format of the depth of the views that draw surfaces with a stencil, none on a device that draws no depth with a stencil the way the views need theirs.
    [[nodiscard]] std::optional<gpu::Device::PixelFormat> getStencilDepthFormat() const noexcept {
        return stencilDepthFormat;
    }

    // The format of the shadow atlas, none on a device that draws no shadow maps.
    [[nodiscard]] std::optional<gpu::Device::PixelFormat> getShadowFormat() const noexcept {
        return shadowFormat;
    }

    // The format of the stencil images of the shadow volumes and planar shadows, none on a device that draws no depth with stencil or samples no depth of the views.
    [[nodiscard]] std::optional<gpu::Device::PixelFormat> getScreenStencilFormat() const noexcept {
        return screenStencilFormat;
    }

    // Whether programs sample the depth of the views.
    [[nodiscard]] bool samplesDepth() const noexcept;

    // Whether a view draws the motion of its pixels, which effects and antialiasings read.
    [[nodiscard]] bool drawsMotion() const noexcept;

    // Whether a view marches through the clouds with a body of an atmosphere, up to the surfaces of its depth.
    [[nodiscard]] bool marchesClouds() const noexcept;

    // Whether a view draws its depth as the distances that compute programs read.
    [[nodiscard]] bool drawsSceneDepth() const noexcept;

    // Whether compute programs cull the copies of the draws of many copies. They write the places they keep and the arguments of the draws, and read the records and the places of a draw.
    [[nodiscard]] bool cullsCopies() const noexcept;

    // Whether compute programs list the lights of the clusters of the views.
    [[nodiscard]] bool listsLights() const noexcept;

    // Whether a view draws its light into images of the format.
    [[nodiscard]] bool drawsLight(gpu::Device::PixelFormat format) const noexcept;

    // Whether a view of the format draws the samples in each pixel, and the count that suits the device in the format.
    [[nodiscard]] bool drawsSamples(int samples, gpu::Device::PixelFormat format) const noexcept;
    [[nodiscard]] int getDefaultSamples(gpu::Device::PixelFormat format) const noexcept;

    // The most samples up to a count that a view of the format draws in each pixel, or for 0 the count that suits the device.
    [[nodiscard]] int fitSamples(int samples, gpu::Device::PixelFormat format) const noexcept;

    // Whether the samples of a view of the format resolve by their weights.
    [[nodiscard]] bool weighsSamples(int samples, gpu::Device::PixelFormat format) const noexcept;

    // Whether a view with the samples weighs its blended surfaces.
    [[nodiscard]] bool weighsTransparency(int samples) const noexcept;

    // Whether a device samples the images that hold the splats of a cloud, and the sentence of one that does not, which refuses every cloud.
    [[nodiscard]] static bool holdsSplats(const gpu::Device::Capabilities& device) noexcept;
    static constexpr std::string_view kNoSplats = "This device samples no images of floats or of half floats, which hold the splats of a cloud, so it draws no gaussian splats.";

    // The format of the layer of the clouds of splats of a view with the samples.
    [[nodiscard]] gpu::Device::PixelFormat getSplatFormat(int samples) const noexcept;

    // Whether the atlas keeps the moments of the variance filters with the pyramids of the soft shadows and the light that transparent casters let through.
    [[nodiscard]] bool drawsMoments() const noexcept;
    [[nodiscard]] bool drawsTransmittance() const noexcept;

    // How a feature of `kFeatures` runs, for the views of cameras that name no format and no samples, and the sentence that says what the device lacks where it does not run as itself.
    [[nodiscard]] Support getSupport(Kind kind) const;
    [[nodiscard]] std::string_view getReason(Kind kind) const noexcept;

    // The formats of the images that weighted transparency adds its surfaces and multiplies what they let through into, of the moments of the shadows and of the light through transparent casters.
    static constexpr gpu::Device::PixelFormat kSumsFormat = gpu::Device::PixelFormat::Rgba16Float;
    static constexpr gpu::Device::PixelFormat kRevealageFormat = gpu::Device::PixelFormat::R8;
    static constexpr gpu::Device::PixelFormat kMomentsFormat = gpu::Device::PixelFormat::Rgba16Float;
    static constexpr gpu::Device::PixelFormat kTransmittanceFormat = gpu::Device::PixelFormat::Rgba16Float;

  private:
    [[nodiscard]] std::optional<gpu::Device::PixelFormat> findStencilDepthFormat() const noexcept;
    [[nodiscard]] std::optional<gpu::Device::PixelFormat> findShadowFormat() const noexcept;

    // Whether the device does what a feature alone needs, whatever the features it builds on do.
    [[nodiscard]] bool runs(Kind kind) const noexcept;

    // The feature that a feature builds on, which decides for both where it does not run at all.
    [[nodiscard]] static std::optional<Kind> getBase(Kind kind) noexcept;

    // Whether views draw something close to the feature where it does not run as itself.
    [[nodiscard]] bool hasFallback(Kind kind) const noexcept;

    gpu::Device::Capabilities capabilities;
    Tier3D tier = Tier3D::Portable;
    gpu::Device::PixelFormat colorFormat = gpu::Device::PixelFormat::Rgba8Srgb;
    gpu::Device::PixelFormat depthFormat = gpu::Device::PixelFormat::Depth32Float;
    std::optional<gpu::Device::PixelFormat> stencilDepthFormat;
    std::optional<gpu::Device::PixelFormat> shadowFormat;
    std::optional<gpu::Device::PixelFormat> screenStencilFormat;
};

} // namespace haylen::graphics3d
