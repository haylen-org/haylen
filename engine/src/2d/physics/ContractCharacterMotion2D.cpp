#include "2d/physics/ContractCharacterMotion2D.hpp"

#include <utility>

#include "2d/physics/ContractSimulation2D.hpp"
#include "2d/physics/ContractTypes2D.hpp"
#include "2d/physics/Shapes2DService.hpp"
#include "haylen/2d/physics/Character2D.hpp"

namespace haylen::physics2d {

ContractCharacterMotion2D::~ContractCharacterMotion2D() {
    client.release();
    shapes.endLoan(lent);
}

CharacterMotion2D::State ContractCharacterMotion2D::move(math::Vec2 delta) {
    return ContractTypes2D::fromContract(client.move(delta));
}

CharacterMotion2D::State ContractCharacterMotion2D::setPosition(math::Vec2 value) {
    return ContractTypes2D::fromContract(client.setPosition(value));
}

bool ContractCharacterMotion2D::setShape(const std::shared_ptr<const CollisionShape2D>& shape, Fit fit) {
    const HaylenHandle next = shapes.lend(shape);
    bool taken = false;
    try {
        taken = client.setShape(next, ContractTypes2D::toEnum<CharacterMotion2DClient::Fit>(fit));
    } catch (...) {
        shapes.endLoan(next);
        throw;
    }

    if (!taken) {
        shapes.endLoan(next);
        return false;
    }

    shapes.endLoan(std::exchange(lent, next));
    simulation.keepBodyShape(body, Character2D::makeBodyShape(*shape, stepHeight));
    return true;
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
