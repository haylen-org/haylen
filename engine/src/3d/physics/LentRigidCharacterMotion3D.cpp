#include "3d/physics/LentRigidCharacterMotion3D.hpp"

#include <utility>

#include "3d/physics/ContractTypes3D.hpp"
#include "3d/physics/LentShape3D.hpp"

namespace haylen::physics3d {

LentRigidCharacterMotion3D::LentRigidCharacterMotion3D(std::unique_ptr<RigidCharacterMotion3D> lent) noexcept : motion(std::move(lent)) {}

// The receiver owns the lent object from here on and ends it with `release`.
RigidCharacterMotion3DClient LentRigidCharacterMotion3D::lend(std::unique_ptr<RigidCharacterMotion3D> motion) {
    auto* lent = new LentRigidCharacterMotion3D(std::move(motion));
    return lent->getClient();
}

void LentRigidCharacterMotion3D::findGround() noexcept {
    motion->findGround();
}

haylen::math::Vec3 LentRigidCharacterMotion3D::getVelocity() noexcept {
    return motion->getVelocity();
}

void LentRigidCharacterMotion3D::setVelocity(haylen::math::Vec3 value) noexcept {
    motion->setVelocity(value);
}

BodyTransform3D LentRigidCharacterMotion3D::getTransform() noexcept {
    return ContractTypes3D::toContract(motion->getTransform());
}

void LentRigidCharacterMotion3D::setTransform(const BodyTransform3D& value) {
    motion->setTransform(ContractTypes3D::fromContract(value));
}

CharacterMotion3DClient::Ground LentRigidCharacterMotion3D::getGround() noexcept {
    return ContractTypes3D::toContract(motion->getGround());
}

bool LentRigidCharacterMotion3D::setShape(Shape3DClient shape, CharacterMotion3DClient::Fit fit) {
    return motion->setShape(LentShape3D::find(shape), ContractTypes3D::toEnum<CharacterFit3D>(fit));
}

void LentRigidCharacterMotion3D::configure(const RigidCharacterMotion3DClient::Options& options) {
    motion->configure(ContractTypes3D::fromContract(options));
}

HaylenHandle LentRigidCharacterMotion3D::getBodyId() noexcept {
    return motion->getBodyId().value_or(0);
}

void LentRigidCharacterMotion3D::release() noexcept {
    delete this;
}

} // namespace haylen::physics3d
