#include "2d/physics/ContractContactFilter2D.hpp"

#include "2d/physics/ContractTypes2D.hpp"

namespace haylen::physics2d {

bool ContractContactFilter2D::validate(Simulation2D::BodyId first, Simulation2D::BodyId second) {
    return client.validate(first, second);
}

// The points of the contact cross from storage on the stack, so a contact allocates nothing on the threads of the step.
void ContractContactFilter2D::adjust(const Simulation2D::Contact& contact, ContactListener2D::Settings& material) {
    ContractTypes2D::ContactPoints points{};
    const ContactFilter2DClient::Contact crossing = ContractTypes2D::toContract(contact, points);
    material = ContractTypes2D::fromContract(client.adjust(crossing, ContractTypes2D::toContract(material)));
}

} // namespace haylen::physics2d
