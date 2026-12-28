#include "3d/physics/ContractRigidCharacterMotion3D.hpp"

#include "3d/physics/ContractShape3D.hpp"
#include "3d/physics/ContractSimulation3D.hpp"
#include "3d/physics/ContractTypes3D.hpp"

namespace haylen::physics3d {

ContractRigidCharacterMotion3D::ContractRigidCharacterMotion3D(RigidCharacterMotion3DClient motion, ContractSimulation3D& owner, const std::shared_ptr<const CollisionShape3D>& shape) : client(motion), simulation(owner), body(getBodyId()) {
    if (body) {
        simulation.trackBody(*body, shape);
    }
}

ContractRigidCharacterMotion3D::~ContractRigidCharacterMotion3D() {
    client.release();
    if (body) {
        simulation.forgetBody(*body);
    }
}

void ContractRigidCharacterMotion3D::findGround() {
    client.findGround();
}

math::Vec3 ContractRigidCharacterMotion3D::getVelocity() const {
    return client.getVelocity();
}

void ContractRigidCharacterMotion3D::setVelocity(math::Vec3 value) {
    client.setVelocity(value);
}

Body3D::Transform ContractRigidCharacterMotion3D::getTransform() const {
    return ContractTypes3D::fromContract(client.getTransform());
}

void ContractRigidCharacterMotion3D::setTransform(const Body3D::Transform& value) {
    client.setTransform(ContractTypes3D::toContract(value));
}

CharacterGround3D::Found ContractRigidCharacterMotion3D::getGround() const {
    return ContractTypes3D::fromContract(client.getGround());
}

bool ContractRigidCharacterMotion3D::setShape(const std::shared_ptr<const CollisionShape3D>& value, CharacterFit3D fit) {
    if (!client.setShape(ContractShape3D::clientOf(value), ContractTypes3D::toEnum<CharacterMotion3DClient::Fit>(fit))) {
        return false;
    }

    if (body) {
        simulation.trackBody(*body, value);
    }

    return true;
}

void ContractRigidCharacterMotion3D::configure(const RigidCharacter3D::Options& value) {
    client.configure(ContractTypes3D::toContract(value));
}

std::optional<std::uint64_t> ContractRigidCharacterMotion3D::getBodyId() const {
    const HaylenHandle inner = client.getBodyId();
    if (inner == 0) {
        return std::nullopt;
    }

    return inner;
}

} // namespace haylen::physics3d
