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

    // A quality that leaves the samples to the device draws one under an antialiasing that gathers them over the frames.
    const bool gathers = !camera.samples && !shared.quality.samples && postChain.gathersSamples(camera);
    const int asked = gathers ? 1 : camera.samples.value_or(shared.quality.samples.value_or(0));
    if (camera.samples) {
        Camera3D::checkSamples(asked);
    }

    return {format, shared.deviceSupport.fitSamples(asked, format)};
}

} // namespace haylen::graphics3d
