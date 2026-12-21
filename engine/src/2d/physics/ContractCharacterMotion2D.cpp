#include "2d/physics/ContractCharacterMotion2D.hpp"

#include "2d/physics/ContractTypes2D.hpp"

namespace haylen::physics2d {

ContractCharacterMotion2D::~ContractCharacterMotion2D() {
    client.release();
}

CharacterMotion2D::State ContractCharacterMotion2D::move(math::Vec2 delta) {
    return ContractTypes2D::fromContract(client.move(delta));
}

CharacterMotion2D::State ContractCharacterMotion2D::setPosition(math::Vec2 value) {
    return ContractTypes2D::fromContract(client.setPosition(value));
}

math::Vec2 ContractCharacterMotion2D::clip(math::Vec2 velocity) const {
    return client.clip(velocity);
}

void ContractCharacterMotion2D::leaveGround() {
    client.leaveGround();
}

CharacterMotion2D::Ground ContractCharacterMotion2D::getGround() const {
    return ContractTypes2D::fromContract(client.getGround());
}

void ContractCharacterMotion2D::configure(float maxSlopeAngle, float floorDistance) {
    client.configure({.maxSlopeAngle = maxSlopeAngle, .floorDistance = floorDistance});
}

void ContractCharacterMotion2D::saveState(std::vector<std::byte>& bytes) const {
    client.saveState(ContractTypes2D::appendBytesTo(bytes));
}

bool ContractCharacterMotion2D::restoreState(std::span<const std::byte>& bytes) {
    return ContractTypes2D::restoreFrom(client, bytes);
}

void ContractCharacterMotion2D::hashState(core::Fnv1a<std::uint64_t>& hash) const {
    hash = core::Fnv1a<std::uint64_t>(client.hashState(hash.getValue()));
}

} // namespace haylen::physics2d
