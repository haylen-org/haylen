#include "3d/physics/LentCharacterMotion3D.hpp"

#include <utility>

#include "3d/physics/ContractTypes3D.hpp"
#include "3d/physics/LentShape3D.hpp"

namespace haylen::physics3d {

LentCharacterMotion3D::LentCharacterMotion3D(std::unique_ptr<CharacterMotion3D> lent) noexcept : motion(std::move(lent)) {}

// The receiver owns the lent object from here on and ends it with `release`.
CharacterMotion3DClient LentCharacterMotion3D::lend(std::unique_ptr<CharacterMotion3D> motion) {
    auto* lent = new LentCharacterMotion3D(std::move(motion));
    return lent->getClient();
}

haylen::math::Vec3 LentCharacterMotion3D::move(const CharacterMotion3DClient::Move& request) {
    return motion->move(request.velocity, request.gravity, request.deltaSeconds);
}

void LentCharacterMotion3D::refreshGround() noexcept {
    motion->refreshGround();
}

BodyTransform3D LentCharacterMotion3D::getTransform() noexcept {
    return ContractTypes3D::toContract(motion->getTransform());
}

void LentCharacterMotion3D::setTransform(const BodyTransform3D& value) {
    motion->setTransform(ContractTypes3D::fromContract(value));
}

CharacterMotion3DClient::Ground LentCharacterMotion3D::getGround() noexcept {
    return ContractTypes3D::toContract(motion->getGround());
}

bool LentCharacterMotion3D::setShape(Shape3DClient shape, CharacterMotion3DClient::Fit fit) {
    return motion->setShape(LentShape3D::find(shape), ContractTypes3D::toEnum<CharacterFit3D>(fit));
}

void LentCharacterMotion3D::configure(const CharacterMotion3DClient::Options& options) {
    motion->configure(ContractTypes3D::fromContract(options));
}

HaylenHandle LentCharacterMotion3D::getBodyId() noexcept {
    return motion->getBodyId().value_or(0);
}

void LentCharacterMotion3D::release() noexcept {
    delete this;
}

} // namespace haylen::physics3d
