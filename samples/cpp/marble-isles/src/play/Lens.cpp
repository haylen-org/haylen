#include "play/Lens.hpp"

#include <algorithm>
#include <cmath>

#include "haylen/3d/graphics/AmbientOcclusion3D.hpp"
#include "haylen/3d/graphics/Bloom3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/graphics/Viewport.hpp"

namespace marble {

using haylen::graphics3d::Bloom3D;
using haylen::graphics3d::Camera3D;
using haylen::graphics3d::PostSettings3D;

Camera3D Lens::makeCamera(haylen::core::Engine& engine) {
    Camera3D camera = engine.getService<haylen::graphics3d::Graphics3DPlugin>().makeCamera();
    camera.clear = Camera3D::Clear::Environment;
    camera.nearPlane = 0.15F;
    camera.farPlane = 400.0F;
    camera.exposure = 0.92F;
    camera.effects = {"ambientOcclusion"};
    camera.post.toneMapping = "neutral";
    camera.post.effects = {{.name = "bloom", .settings = PostSettings3D::of(Bloom3D::Options{.intensity = 0.05F, .threshold = 1.0F})}};
    camera.post.grading.saturation = 1.06F;
    return camera;
}

void Lens::fit(Camera3D& camera, float aspect) {
    const float narrow = 2.0F * std::atan(std::tan(kNarrowest / 2.0F) / std::max(aspect, 0.2F));
    camera.fieldOfView = std::clamp(narrow, kFieldOfView, 1.35F);
}

float Lens::getAspect(haylen::core::Engine& engine) {
    const haylen::math::Rect2D visible = engine.getService<haylen::graphics::Viewport>().getVisibleRect();
    return visible.width / std::max(visible.height, 1.0F);
}

} // namespace marble
