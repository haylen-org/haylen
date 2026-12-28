#include "world/Bumper.hpp"

#include <cmath>
#include <memory>

#include "world/Marble.hpp"

namespace marble {

using haylen::math::Mat4;
using haylen::math::Quat;
using haylen::math::Vec3;
using haylen::physics3d::Body3D;
using haylen::physics3d::CollisionShape3D;

Bumper::Bumper(Stage& stage, const CourseData::Place& where) : place(where), figure(stage.getView(), stage.loadModel("models/moving/bumper"), where.getTransform()) {
    const float scale = place.scale;
    const auto shape = stage.makeShape(CollisionShape3D::Capsule{.height = 2.4F * scale, .radius = 0.86F * scale});
    body = stage.getPhysics().addBody({.type = Body3D::Type::Static, .shape = shape, .position = place.position, .filter = {.category = stage.getCategory("world")}});
}

void Bumper::step(float) {}

void Bumper::update(float seconds, float) {
    sinceHit += seconds;
    const float swing = std::exp(-6.0F * sinceHit) * std::cos(26.0F * sinceHit) * 0.28F;
    figure.setPart("cap", Mat4::compose({}, Quat::identity(), {1.0F + swing, 1.0F - swing, 1.0F + swing}));
}

bool Bumper::touch(const Body3D& other, Marble& marble) {
    if (other != body) {
        return false;
    }

    Vec3 away = marble.getPosition() - place.position;
    away.y = 0.0F;
    marble.push(away.getNormalized() * kThrow + Vec3{0.0F, kLift, 0.0F});
    sinceHit = 0.0F;
    return true;
}

} // namespace marble
