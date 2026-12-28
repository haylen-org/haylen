#include "3d/physics/ContractCharacterMotion3D.hpp"

#include "3d/physics/ContractShape3D.hpp"
#include "3d/physics/ContractSimulation3D.hpp"
#include "3d/physics/ContractTypes3D.hpp"

namespace haylen::physics3d {

ContractCharacterMotion3D::ContractCharacterMotion3D(CharacterMotion3DClient motion, ContractSimulation3D& owner, const Character3D::Options& options) : client(motion), simulation(owner), shape(options.shape), innerShape(options.innerShape) {
    trackBody();
}

ContractCharacterMotion3D::~ContractCharacterMotion3D() {
    client.release();
    if (body) {
        simulation.forgetBody(*body);
    }
}

math::Vec3 ContractCharacterMotion3D::move(math::Vec3 velocity, math::Vec3 gravity, float deltaSeconds) {
    return client.move({.velocity = velocity, .gravity = gravity, .deltaSeconds = deltaSeconds});
}

void ContractCharacterMotion3D::refreshGround() {
    client.refreshGround();
}

Body3D::Transform ContractCharacterMotion3D::getTransform() const {
    return ContractTypes3D::fromContract(client.getTransform());
}

void ContractCharacterMotion3D::setTransform(const Body3D::Transform& value) {
    client.setTransform(ContractTypes3D::toContract(value));
}

CharacterGround3D::Found ContractCharacterMotion3D::getGround() const {
    return ContractTypes3D::fromContract(client.getGround());
}

bool ContractCharacterMotion3D::setShape(const std::shared_ptr<const CollisionShape3D>& value, CharacterFit3D fit) {
    if (!client.setShape(ContractShape3D::clientOf(value), ContractTypes3D::toEnum<CharacterMotion3DClient::Fit>(fit))) {
        return false;
    }

    shape = value;
    trackBody();
    return true;
}

void ContractCharacterMotion3D::configure(const Character3D::Options& value) {
    client.configure(ContractTypes3D::toContract(value));
    innerShape = value.innerShape;
    trackBody();
}

std::optional<std::uint64_t> ContractCharacterMotion3D::getBodyId() const {
    const HaylenHandle inner = client.getBodyId();
    if (inner == 0) {
        return std::nullopt;
    }

    return inner;
}

void ContractCharacterMotion3D::trackBody() {
    if (body) {
        simulation.forgetBody(*body);
    }

    body = getBodyId();
    if (body) {
        simulation.trackBody(*body, innerShape != nullptr ? innerShape : shape);
    }
}

} // namespace haylen::physics3d
