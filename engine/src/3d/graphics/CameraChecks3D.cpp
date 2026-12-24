#include "3d/graphics/CameraChecks3D.hpp"

#include <format>
#include <stdexcept>

#include "haylen/3d/graphics/ClipPlanes3D.hpp"
#include "math/ColorCheck.hpp"

namespace haylen::graphics3d {

// The checks of a camera that every view of it takes, which return the format of its light and the samples of its pixels.
std::pair<gpu::Device::PixelFormat, int> CameraChecks3D::checkCamera(const Camera3D& camera) {
    camera.checkLogarithmicDepth();
    camera.checkEffects();
    camera.checkBackground();
    math::ColorCheck::check(camera.clearColor, "clearColor", "a camera");
    Camera3D::checkLodFadeDuration(camera.lodFadeDuration);
    postChain.checkEffects(camera);
    postChain.checkAntialiasing(camera);
    postChain.checkPostEffects(camera);
    postChain.checkToneMapping(camera);
    debugViewDrawer.checkDebugView(camera.debugView);
    ClipPlanes3D::check(camera.clipPlanes);
    const gpu::Device::PixelFormat format = viewImages.chooseFormat(camera);
    const int fitting = postChain.gathersSamples(camera) ? 1 : shared.deviceSupport.getDefaultSamples(format);
    const int samples = camera.samples.value_or(fitting);
    Camera3D::checkSamples(samples);
    if (!shared.deviceSupport.drawsSamples(samples, format)) {
        throw std::invalid_argument(std::format("This device draws no {} samples in the formats of this 3D view. Leave the samples of the camera unset for the count the device draws, {}.", samples, fitting));
    }

    return {format, samples};
}

} // namespace haylen::graphics3d
