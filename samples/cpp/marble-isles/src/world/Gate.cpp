#include "world/Gate.hpp"

#include <array>
#include <cmath>

#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Quat.hpp"

namespace marble {

using haylen::graphics3d::Material3D;
using haylen::graphics3d::Mesh3D;
using haylen::graphics3d::Primitives3D;
using haylen::math::Color;
using haylen::math::Mat4;
using haylen::math::Quat;
using haylen::math::Vec3;

Gate::Gate(Stage& stage, const CourseData::Place& where) : place(where), figure(stage.getView(), stage.loadModel("models/moving/gate"), where.getTransform()), light(Material3D::create({.alphaMode = Material3D::AlphaMode::Blend, .doubleSided = true, .shader = stage.loadShader("portal")})) {
    light.set("portal_outer", Color::fromHex(0x2F86F6FFU).getLinear());
    shine(1.0F);

    const float size = kRadius * 2.0F;
    const Mesh3D disc = Mesh3D::create(stage.getEngine().getGraphics(), Primitives3D::quad({.size = {size, size}, .tangents = false}));
    stage.getView()->add({.mesh = disc, .materials = {light}, .transform = Mat4::compose(getCenter(), Quat::fromAxisAngle(Vec3::up(), place.yaw), {1.0F, 1.0F, 1.0F}), .castsShadows = false});
}

bool Gate::holds(Vec3 marble) const {
    const Vec3 offset = marble - getCenter();
    const float depth = Vec3::dot(offset, place.getForward());
    return std::abs(depth) < 0.5F && offset.getLength() < kRadius + 0.3F;
}

void Gate::flare() {
    flash = 1.0F;
}

void Gate::update(float seconds) {
    flash *= std::exp(-1.8F * seconds);
    shine(1.0F + flash * 3.0F);
}

void Gate::shine(float strength) {
    Color inner = Color::fromHex(0xBFF4FFFFU).getLinear();
    inner.a = strength;
    light.set("portal_inner", inner);
}

Vec3 Gate::getCenter() const {
    return place.position + Vec3{0.0F, 1.75F, 0.0F};
}

} // namespace marble
