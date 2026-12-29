#include "3d/graphics/DeviceSupport3D.hpp"

#include <cstdint>
#include <string>

#include "3d/graphics/EnvironmentBaker3D.hpp"
#include "3d/graphics/FogGrid3D.hpp"
#include "3d/graphics/LightProbeGrids3D.hpp"
#include "3d/graphics/PathTracer3D.hpp"
#include "3d/graphics/SceneDepthPass3D.hpp"
#include "3d/graphics/ScreenShadows3D.hpp"
#include "3d/graphics/ShadingRates3D.hpp"
#include "3d/graphics/ShadowPlanner3D.hpp"

namespace haylen::graphics3d {

DeviceSupport3D::DeviceSupport3D(const gpu::Device::Capabilities& device) : capabilities(device), tier(device.hasStorageBuffers() ? Tier3D::Modern : Tier3D::Portable) {
    if (!capabilities.getFormat(gpu::Device::PixelFormat::Depth32Float).render) {
        depthFormat = gpu::Device::PixelFormat::Depth24Stencil8;
    }

    if (drawsLight(gpu::Device::PixelFormat::Rgba16Float)) {
        colorFormat = gpu::Device::PixelFormat::Rgba16Float;
    }

    stencilDepthFormat = findStencilDepthFormat();
    shadowFormat = findShadowFormat();

    // The volumes and planar shadows compare with the depth of the view, which they copy into their stencil image.
    if (samplesDepth()) {
        screenStencilFormat = ScreenShadows3D::findFormat(capabilities);
    }
}

bool DeviceSupport3D::samplesDepth() const noexcept {
    return capabilities.getFormat(depthFormat).sample;
}

bool DeviceSupport3D::cullsCopies() const noexcept {
    return tier == Tier3D::Modern && capabilities.compute && capabilities.indirectBuffers && capabilities.maxComputeStorageBuffers >= 4;
}

bool DeviceSupport3D::listsLights() const noexcept {
    return tier == Tier3D::Modern && capabilities.compute;
}

bool DeviceSupport3D::drawsMotion() const noexcept {
    return capabilities.getFormat(ViewEffect3D::kMotionFormat).render;
}

bool DeviceSupport3D::marchesClouds() const noexcept {
    return tier == Tier3D::Modern && samplesDepth();
}

// The output of a view reads its image between the pixels, so the format filters too.
bool DeviceSupport3D::drawsLight(gpu::Device::PixelFormat format) const noexcept {
    const gpu::Device::FormatSupport& support = capabilities.getFormat(format);
    return support.render && support.blend && support.filter;
}

bool DeviceSupport3D::drawsSamples(int samples, gpu::Device::PixelFormat format) const noexcept {
    const auto bit = static_cast<std::uint8_t>(samples);
    return (capabilities.getFormat(format).sampleCounts & bit) != 0 && (capabilities.getFormat(depthFormat).sampleCounts & bit) != 0;
}

// A view takes 4 samples where the device draws them in its format and its depth, or else 2, or else 1.
int DeviceSupport3D::getDefaultSamples(gpu::Device::PixelFormat format) const noexcept {
    for (const int samples : {kDefaultSamples, 2}) {
        if (drawsSamples(samples, format)) {
            return samples;
        }
    }

    return 1;
}

// The device draws 1 sample in every format of a view.
int DeviceSupport3D::fitSamples(int samples, gpu::Device::PixelFormat format) const noexcept {
    if (samples == 0) {
        return getDefaultSamples(format);
    }

    while (samples > 1 && !drawsSamples(samples, format)) {
        samples /= 2;
    }

    return samples;
}

// The samples resolve by their weights where the device reads them one by one in the format, and by the plain average of the hardware elsewhere, as on WebGL2 and OpenGL ES 3.0.
bool DeviceSupport3D::weighsSamples(int samples, gpu::Device::PixelFormat format) const noexcept {
    return capabilities.multisampledTextures && (capabilities.getFormat(format).sampledCounts & static_cast<unsigned>(samples)) != 0;
}

// Weighted transparency adds half floats with blending into images of the samples of the view, and the revealage multiplies bytes.
bool DeviceSupport3D::weighsTransparency(int samples) const noexcept {
    const gpu::Device::FormatSupport& sums = capabilities.getFormat(kSumsFormat);
    const gpu::Device::FormatSupport& revealed = capabilities.getFormat(kRevealageFormat);
    return sums.render && sums.blend && revealed.render && revealed.blend && drawsSamples(samples, kSumsFormat) && drawsSamples(samples, kRevealageFormat);
}

bool DeviceSupport3D::holdsSplats(const gpu::Device::Capabilities& device) noexcept {
    return device.getFormat(gpu::Device::PixelFormat::Rgba32Float).sample && device.getFormat(gpu::Device::PixelFormat::Rgba16Float).sample && device.getFormat(gpu::Device::PixelFormat::R32Float).sample;
}

// The layer of the clouds keeps half floats where the device blends them with the samples of the view, whose colors past 1 stay as bright as the harmonics make them, and bytes elsewhere.
gpu::Device::PixelFormat DeviceSupport3D::getSplatFormat(int samples) const noexcept {
    constexpr gpu::Device::PixelFormat kHalf = gpu::Device::PixelFormat::Rgba16Float;
    const gpu::Device::FormatSupport& half = capabilities.getFormat(kHalf);
    return half.render && half.blend && half.sample && drawsSamples(samples, kHalf) ? kHalf : gpu::Device::PixelFormat::Rgba8;
}

// The moments of the variance filters and the pyramids of the soft shadows keep half floats that the device draws into and blends between texels.
bool DeviceSupport3D::drawsMoments() const noexcept {
    const gpu::Device::FormatSupport& support = capabilities.getFormat(kMomentsFormat);
    return support.render && support.sample && support.filter;
}

// The transmittance map keeps half floats that the device draws into and blends, multiplying their colors and keeping the nearest depth.
bool DeviceSupport3D::drawsTransmittance() const noexcept {
    const gpu::Device::FormatSupport& support = capabilities.getFormat(kTransmittanceFormat);
    return support.render && support.sample && support.blend;
}

DeviceSupport3D::Support DeviceSupport3D::getSupport(Kind kind) const {
    if (const std::optional<Kind> base = getBase(kind)) {
        Support built = getSupport(*base);
        if (built.state == Support::State::Unsupported) {
            return built;
        }
    }

    if (runs(kind)) {
        return {};
    }

    return {.state = hasFallback(kind) ? Support::State::Fallback : Support::State::Unsupported, .reason = std::string(getReason(kind))};
}

std::string_view DeviceSupport3D::getReason(Kind kind) const noexcept {
    switch (kind) {
    case Kind::ColorFormat:
        return "This device draws, blends or filters no images of half floats, so 3D views keep their light in 8 bits, compressed as x / (1 + x): translucent surfaces and the edges that the samples of a pixel smooth mix the compressed light, so a translucent surface over bright light comes out darker than in floats.";
    case Kind::Environment:
        return "This device draws, filters or makes the mip levels of no images of half floats, so 3D views draw without their environments: no sky light, reflections or background of the environment.";
    case Kind::ReflectionProbes:
        return "This device draws, filters or makes the mip levels of no images of half floats, so the reflection probes of 3D give their surfaces no light.";
    case Kind::LightProbeGrids:
        return "This device draws, filters or makes the mip levels of no images of half floats, so the grids of light probes of 3D give their surfaces no light, which take the ambient light of the world.";
    case Kind::Samples:
        return "This device draws fewer samples in each pixel of a 3D view than the app asks for, or than the 4 of a device that draws them, so the edges of its surfaces show more steps.";
    case Kind::SampleResolve:
        return "This device resolves the samples of 3D views by their plain average, since it reads no samples one by one in the format of the views, so the edges of very bright surfaces may show steps.";
    case Kind::Transparency:
        return "This device draws or blends no images of half floats with the samples of the view, which weighted transparency adds its surfaces into, so 3D views whose cameras ask for weighted transparency draw their blended surfaces sorted from back to front.";
    case Kind::Transmission:
        return samplesDepth() ? "This device breaks the comparisons of the shadow maps of 3D where a draw also reads their depths, as transmissive surfaces do, so the transmissive surfaces of 3D views draw without the light behind them." : "This device samples no depth image that it draws into, which the shadows and the depth of the view that transmissive surfaces read need, so the transmissive surfaces of 3D views draw without the light behind them.";
    case Kind::TransmissionBlur:
        return "This device makes no smaller levels of the light of 3D views, which rough transmissive surfaces read, so the light behind them stays sharp.";
    case Kind::Stencil:
        return "This device draws no depth image with a stencil that 3D views can use, so the materials with a stencil draw as if they had none and no cap closes the cuts of clip planes.";
    case Kind::Splats:
        return !holdsSplats(capabilities) ? kNoSplats : "This device draws or blends no images of half floats with the samples of the view, so clouds of splats keep their colors in 8 bits, which hold nothing brighter than white.";
    case Kind::Outlines:
        return "This device samples no depth image that it draws into, which the outlines of mesh instances read to tell the parts in sight from the hidden ones, so 3D views draw no outlines.";
    case Kind::AutoExposure:
        return "This device draws into no images of one channel of half floats, which an automatic exposure measures, so 3D views keep the exposure of their cameras.";
    case Kind::Shadows:
        return capabilities.depthReadsBesideComparisons ? "This device draws into no depth image that it also samples, so the lights of 3D cast no shadows on it." : "This device breaks the comparisons of the shadow maps of 3D where a draw also reads their depths, so the lights of 3D cast no shadows on it.";
    case Kind::ShadowAtlas:
        return "The images of this device are smaller than the atlas of the shadow maps, so the shadow maps of 3D take fewer texels on a side than they ask for.";
    case Kind::ShadowEdges:
        return "This device blends no comparisons of the shadow maps of 3D, so the edges of the shadows show the texels of the maps.";
    case Kind::ShadowFilter:
        return "This device draws into no images of half floats that it also filters, which the \"pcss\", \"vsm\" and \"evsm\" shadow filters of 3D lights read, so those lights filter their shadows with \"pcf\".";
    case Kind::ShadowTransmittance:
        return "This device draws into no images of half floats that it also blends, which the shadows of transparent 3D surfaces keep the light they let through in, so transmissive surfaces cast whole shadows and blended surfaces cast none.";
    case Kind::ScreenShadows:
        return !samplesDepth() ? "This device samples no depth image of 3D views, which the volumes and planar shadows of lights compare with, so the lights of 3D views that cast their shadows as volumes or onto a plane cast none." : "This device draws no depth with stencil, which the volumes and planar shadows of lights need, so the lights of 3D views that cast their shadows as volumes or onto a plane cast none.";
    case Kind::Caustics:
        return "The portable tier of the 3D renderer focuses no caustics, so the transmissive 3D surfaces whose materials ask for them tint their shadows without brightening them.";
    case Kind::Anchors:
        return "This device samples no depth image of 3D views, so 3D anchors cannot tell when surfaces cover them and always show.";
    case Kind::SceneDepth:
        return "This device samples no depth image of 3D views or draws into no images of one float, so what simulates on the GPU, such as the particles that collide with the depth of a view, passes through what the view shows.";
    case Kind::VariableRateShading:
        return !ShadingRates3D::runs(capabilities) ? "This device shades no tiles of a view at rates of their own, which only Direct3D 12 and Vulkan do, on the GPUs that hold those rates in an image, so the 3D views whose cameras ask for variable rate shading shade every pixel." : "This device samples no depth image of 3D views or draws into no images of half floats, which hold the motion that variable rate shading follows, so the 3D views whose cameras ask for it shade every pixel.";
    case Kind::LightProbeGridRays:
        return "This device lacks compute programs that read 8 storage buffers, or storage buffers in the stages of its surfaces, so the grids of light probes of 3D whose \"update\" is \"live\" capture the world by their interval instead of following it.";
    case Kind::VolumetricFog:
        return "This device runs no compute programs, so a volumetric fog of 3D glows around the sun alone, without the shadows and the lamps in it.";
    case Kind::FogVolumes:
        return "This device runs no compute programs, so the volumes of fog of 3D glow around the sun alone, without the shadows, the lamps and the shafts of light in them, and a view shows fewer of them at once.";
    case Kind::PathTracing:
        return capabilities.largeComputePrograms ? "This device lacks compute programs that read 8 storage buffers, or storage buffers in its fragment stage, so the 3D views whose cameras trace paths draw their surfaces instead." : "The driver of this device never finishes compiling the program that traces paths, so the 3D views whose cameras trace paths draw their surfaces instead.";
    case Kind::VolumetricClouds:
        return tier == Tier3D::Modern ? "This device samples no depth image of 3D views, up to whose surfaces the clouds with a thickness reach, so they show the flat form of their layer." : "The portable tier of the 3D renderer marches through no clouds, so the clouds with a thickness show the flat form of their layer.";
    case Kind::Effect:
    case Kind::PostEffect:
    case Kind::Antialiasing:
    case Kind::ShadowsCut:
    case Kind::ShadowTiles:
    case Kind::ScreenShadowsCut:
    case Kind::DebugDepth:
    case Kind::DebugDrawings:
    case Kind::StreamedLevels:
    case Kind::ReflectionProbeTiles:
    case Kind::LightProbeGridTiles:
    case Kind::FogVolumesCut:
        break;
    }

    return {};
}

// A stencil takes the place of the depth of the views on a device whose format with a stencil draws, samples and multisamples wherever that of the views does, so a view that draws surfaces with a stencil loses nothing else.
std::optional<gpu::Device::PixelFormat> DeviceSupport3D::findStencilDepthFormat() const noexcept {
    const gpu::Device::FormatSupport& plain = capabilities.getFormat(depthFormat);
    for (const gpu::Device::PixelFormat candidate : {gpu::Device::PixelFormat::Depth32FloatStencil8, gpu::Device::PixelFormat::Depth24Stencil8}) {
        const gpu::Device::FormatSupport& support = capabilities.getFormat(candidate);
        const bool samples = support.sample || !plain.sample;
        const bool multisamples = (support.sampleCounts & plain.sampleCounts) == plain.sampleCounts;
        if (support.render && samples && multisamples) {
            return candidate;
        }
    }

    return std::nullopt;
}

// The shadow atlas takes the first depth format that the device draws into, samples and blends the comparisons of, for soft edges, or else the first that it draws into and samples, on a device whose draws keep their comparisons beside the depths that the lit surfaces read.
std::optional<gpu::Device::PixelFormat> DeviceSupport3D::findShadowFormat() const noexcept {
    if (!capabilities.depthReadsBesideComparisons) {
        return std::nullopt;
    }

    constexpr std::array<gpu::Device::PixelFormat, 3> kShadowFormats{gpu::Device::PixelFormat::Depth32Float, gpu::Device::PixelFormat::Depth24Stencil8, gpu::Device::PixelFormat::Depth16};
    for (const bool blended : {true, false}) {
        for (const gpu::Device::PixelFormat format : kShadowFormats) {
            const gpu::Device::FormatSupport& support = capabilities.getFormat(format);
            if (support.render && support.sample && (support.compareFilter || !blended)) {
                return format;
            }
        }
    }

    return std::nullopt;
}

bool DeviceSupport3D::drawsSceneDepth() const noexcept {
    const gpu::Device::FormatSupport& distances = capabilities.getFormat(SceneDepthPass3D::kFormat);
    return samplesDepth() && distances.render && distances.sample;
}

bool DeviceSupport3D::runs(Kind kind) const noexcept {
    const int samples = getDefaultSamples(colorFormat);
    switch (kind) {
    case Kind::ColorFormat:
        return colorFormat == gpu::Device::PixelFormat::Rgba16Float;
    case Kind::Environment:
    case Kind::ReflectionProbes:
    case Kind::LightProbeGrids:
        return EnvironmentBaker3D::canBake(capabilities);
    case Kind::Samples:
        return samples == kDefaultSamples;
    case Kind::SampleResolve:
        return weighsSamples(samples, colorFormat);
    case Kind::Transparency:
        return weighsTransparency(samples);
    case Kind::Transmission:
        return shadowFormat.has_value() && samplesDepth();
    case Kind::TransmissionBlur:
        return capabilities.getFormat(colorFormat).mipmaps;
    case Kind::Stencil:
        return stencilDepthFormat.has_value();
    case Kind::Splats:
        return holdsSplats(capabilities) && getSplatFormat(samples) != gpu::Device::PixelFormat::Rgba8;
    case Kind::Outlines:
    case Kind::Anchors:
        return samplesDepth();
    case Kind::SceneDepth:
        return drawsSceneDepth();
    case Kind::AutoExposure:
        return capabilities.getFormat(gpu::Device::PixelFormat::R16Float).render;
    case Kind::Shadows:
        return shadowFormat.has_value();
    case Kind::ShadowAtlas:
        return capabilities.maxTextureSize >= ShadowPlanner3D::kAtlasWidth;
    case Kind::ShadowEdges:
        return shadowFormat.has_value() && capabilities.getFormat(*shadowFormat).compareFilter;
    case Kind::ShadowFilter:
        return drawsMoments();
    case Kind::ShadowTransmittance:
        return drawsTransmittance();
    case Kind::ScreenShadows:
        return screenStencilFormat.has_value();
    case Kind::Caustics:
        return tier == Tier3D::Modern;
    case Kind::VariableRateShading:
        return ShadingRates3D::runs(capabilities) && samplesDepth() && drawsMotion();
    case Kind::LightProbeGridRays:
        return LightProbeGrids3D::canFollow(capabilities);
    case Kind::VolumetricFog:
    case Kind::FogVolumes:
        return FogGrid3D::runs(capabilities);
    case Kind::PathTracing:
        return PathTracer3D::runs(capabilities);
    case Kind::VolumetricClouds:
        return marchesClouds();
    case Kind::Effect:
    case Kind::PostEffect:
    case Kind::Antialiasing:
    case Kind::ShadowsCut:
    case Kind::ShadowTiles:
    case Kind::ScreenShadowsCut:
    case Kind::DebugDepth:
    case Kind::DebugDrawings:
    case Kind::StreamedLevels:
    case Kind::ReflectionProbeTiles:
    case Kind::LightProbeGridTiles:
    case Kind::FogVolumesCut:
        break;
    }

    return true;
}

std::optional<DeviceSupport3D::Kind> DeviceSupport3D::getBase(Kind kind) noexcept {
    switch (kind) {
    case Kind::SampleResolve:
        return Kind::Samples;
    case Kind::TransmissionBlur:
        return Kind::Transmission;
    case Kind::ShadowAtlas:
    case Kind::ShadowEdges:
    case Kind::ShadowFilter:
    case Kind::ShadowTransmittance:
        return Kind::Shadows;
    case Kind::Caustics:
        return Kind::ShadowTransmittance;
    case Kind::LightProbeGridRays:
        return Kind::LightProbeGrids;
    case Kind::VolumetricClouds:
        return Kind::Environment;
    default:
        return std::nullopt;
    }
}

bool DeviceSupport3D::hasFallback(Kind kind) const noexcept {
    switch (kind) {
    case Kind::ColorFormat:
    case Kind::SampleResolve:
    case Kind::Transparency:
    case Kind::TransmissionBlur:
    case Kind::ShadowAtlas:
    case Kind::ShadowEdges:
    case Kind::ShadowFilter:
    case Kind::Anchors:
    case Kind::LightProbeGridRays:
    case Kind::VolumetricFog:
    case Kind::FogVolumes:
    case Kind::VolumetricClouds:
        return true;
    case Kind::Samples:
        return getDefaultSamples(colorFormat) > 1;
    case Kind::Splats:
        return holdsSplats(capabilities);
    default:
        return false;
    }
}

} // namespace haylen::graphics3d
