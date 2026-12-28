#include "3d/graphics/CameraPrograms3D.hpp"

#include <string>

#include "haylen/core/Fnv1a.hpp"

namespace haylen::graphics3d {

std::uint64_t CameraPrograms3D::getKey(const Camera3D& camera, int samples) {
    core::Fnv1a<std::uint64_t> key;
    for (const std::string& effect : camera.effects) {
        key.mix(effect);
        key.mix(std::uint64_t{1});
    }

    for (const Camera3D::PostEffect& effect : camera.post.effects) {
        key.mix(effect.name);
        key.mix(effect.mask ? std::uint64_t{3} : std::uint64_t{2});
    }

    key.mix(camera.antialiasing);
    key.mix(std::uint64_t{4});
    key.mix(camera.post.toneMapping);
    key.mix(static_cast<std::uint64_t>(camera.samples.value_or(samples)));
    key.mix(camera.colorFormat ? static_cast<std::uint64_t>(*camera.colorFormat) + 1 : std::uint64_t{0});
    key.mix(static_cast<std::uint64_t>(camera.upscaling));
    key.mix(static_cast<std::uint64_t>(camera.transparency));
    key.mix(static_cast<std::uint64_t>(camera.clear));
    key.mix(static_cast<std::uint64_t>(camera.background.projection));
    key.mix(static_cast<std::uint64_t>(camera.outputColorSpace));
    for (const bool trait : {camera.post.grading.lut.isValid(), camera.autoExposure.has_value(), camera.logarithmicDepth, camera.depthPrepass, camera.background.depth.isValid(), !camera.clipPlanes.empty(), camera.fog.has_value(), camera.variableRateShading, camera.pathTracing.has_value()}) {
        key.mix(trait ? std::uint64_t{1} : std::uint64_t{0});
    }

    return key.getValue();
}

// The scale of the view stays with its upscaling, since an antialiasing that takes the view to the size of its area gathers its samples at that scale.
void CameraPrograms3D::keep(Camera3D& camera, const Camera3D& shown) {
    camera.effects = shown.effects;
    camera.post.effects = shown.post.effects;
    camera.post.toneMapping = shown.post.toneMapping;
    camera.post.grading.lut = shown.post.grading.lut;
    camera.antialiasing = shown.antialiasing;
    camera.upscaling = shown.upscaling;
    camera.resolutionScale = shown.resolutionScale;
    camera.renderHeight = shown.renderHeight;
    camera.dynamicResolution = shown.dynamicResolution;
    camera.samples = shown.samples;
    camera.colorFormat = shown.colorFormat;
    camera.transparency = shown.transparency;
    camera.clear = shown.clear;
    camera.background = shown.background;
    camera.outputColorSpace = shown.outputColorSpace;
    camera.autoExposure = shown.autoExposure;
    camera.logarithmicDepth = shown.logarithmicDepth;
    camera.depthPrepass = shown.depthPrepass;
    camera.clipPlanes = shown.clipPlanes;
    camera.fog = shown.fog;
    camera.variableRateShading = shown.variableRateShading;
    camera.pathTracing = shown.pathTracing;
}

} // namespace haylen::graphics3d
