#include "3d/physics/jolt/Materials3D.hpp"

#include <algorithm>

namespace haylen::physics3d::jolt {

void Materials3D::install(JPH::PhysicsSystem& system) {
    system.SetCombineFriction(&combineFriction);
    system.SetCombineRestitution(&combineRestitution);
}

JPH::uint64 Materials3D::shiftOf(Body3D::Material which) noexcept {
    return which == Body3D::Material::Friction ? 0 : kRuleBits;
}

Body3D::CombineRule Materials3D::getRule(const JPH::Body& body, Body3D::Material which) noexcept {
    return static_cast<Body3D::CombineRule>((body.GetUserData() >> shiftOf(which)) & kRuleMask);
}

void Materials3D::setRule(JPH::Body& body, Body3D::Material which, Body3D::CombineRule value) noexcept {
    const JPH::uint64 shift = shiftOf(which);
    const JPH::uint64 cleared = body.GetUserData() & ~(kRuleMask << shift);
    body.SetUserData(cleared | (static_cast<JPH::uint64>(value) << shift));
}

float Materials3D::combineFriction(const JPH::Body& first, const JPH::SubShapeID&, const JPH::Body& second, const JPH::SubShapeID&) {
    const Body3D::CombineRule rule = std::max(getRule(first, Body3D::Material::Friction), getRule(second, Body3D::Material::Friction));
    return Body3D::combine(rule, first.GetFriction(), second.GetFriction());
}

float Materials3D::combineRestitution(const JPH::Body& first, const JPH::SubShapeID&, const JPH::Body& second, const JPH::SubShapeID&) {
    const Body3D::CombineRule rule = std::max(getRule(first, Body3D::Material::Restitution), getRule(second, Body3D::Material::Restitution));
    return Body3D::combine(rule, first.GetRestitution(), second.GetRestitution());
}

} // namespace haylen::physics3d::jolt
