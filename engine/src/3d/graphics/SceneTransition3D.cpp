#include "haylen/3d/graphics/SceneTransition3D.hpp"

#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Engine.hpp"

namespace haylen::graphics3d {

float SceneTransition3D::getSwitchProgress() const noexcept {
    return 0.0F;
}

float SceneTransition3D::getExitProgress() const noexcept {
    return 1.0F;
}

std::optional<gpu::Device::PixelFormat> SceneTransition3D::getDepthFormat() const noexcept {
    return depthFormat;
}

void SceneTransition3D::render(core::Engine& engine, const Frames& frames, float progress) {
    Renderer3D& renderer = engine.getService<graphics3d::Graphics3DPlugin>().getRenderer();
    renderer.drawTransition({.kind = kind, .frames = frames, .progress = progress, .color = options.color});
}

} // namespace haylen::graphics3d
