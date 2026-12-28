#include "world/MovingDeck.hpp"

#include <algorithm>
#include <cmath>

namespace marble {

using haylen::math::Mat4;
using haylen::math::Quat;
using haylen::math::Vec3;
using haylen::physics3d::Body3D;
using haylen::physics3d::CollisionShape3D;

MovingDeck::MovingDeck(Stage& owner, const CourseData::Deck& deck) : stage(owner), plan(deck), rotation(Quat::fromAxisAngle(Vec3::up(), deck.yaw)), figure(owner.getView(), owner.loadModel("models/moving/deck"), Mat4::identity()) {
    const auto shape = stage.makeShape(CollisionShape3D::Box{.size = {plan.size.x, kThickness, plan.size.y}, .convexRadius = 0.03F});
    body = stage.getPhysics().addBody({.type = Body3D::Type::Kinematic, .shape = shape, .position = getPlace(0.0F), .rotation = rotation, .friction = 1.0F, .filter = {.category = stage.getCategory("world")}});
}

void MovingDeck::step(float seconds) {
    time = std::fmod(time + seconds, plan.period);
    body.moveTo({.position = getPlace(time), .rotation = rotation}, seconds);
}

void MovingDeck::update(float, float blend) {
    const Body3D::Transform shown = stage.getPhysics().getInterpolatedTransform(body, blend);
    const Vec3 top = shown.position + Vec3{0.0F, kThickness / 2.0F, 0.0F};
    figure.setTransform(Mat4::compose(top, shown.rotation, {plan.size.x, 2.6F, plan.size.y}));
}

// The middle of the deck, which leaves and arrives softly.
Vec3 MovingDeck::getPlace(float moment) const {
    const float half = plan.period / 2.0F;
    const float there = moment < half ? moment / half : 2.0F - moment / half;
    const float share = std::clamp((there - kRest / 2.0F) / (1.0F - kRest), 0.0F, 1.0F);
    const float eased = share * share * (3.0F - 2.0F * share);
    return Vec3::lerp(plan.from, plan.to, eased) - Vec3{0.0F, kThickness / 2.0F, 0.0F};
}

} // namespace marble
