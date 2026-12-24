#include "3d/physics/ContractContactFilter3D.hpp"

#include "3d/physics/ContractTypes3D.hpp"

namespace haylen::physics3d {

bool ContractContactFilter3D::validate(Simulation3D::BodyId first, Simulation3D::BodyId second) {
    return client.validate(first, second);
}

// The points of the contact cross from storage on the stack, so a contact allocates nothing on the threads of the step.
void ContractContactFilter3D::adjust(const Simulation3D::Event& contact, ContactListener3D::Settings& material) {
    ContractTypes3D::ContactPoints points{};
    const ContactFilter3DClient::Contact crossing = ContractTypes3D::toContract(contact, points);
    material = ContractTypes3D::fromContract(client.adjust(crossing, ContractTypes3D::toContract(material)));
}

} // namespace haylen::physics3d
