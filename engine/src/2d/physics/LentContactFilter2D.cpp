#include "2d/physics/LentContactFilter2D.hpp"

#include "2d/physics/ContractTypes2D.hpp"

namespace haylen::physics2d {

bool LentContactFilter2D::validate(HaylenHandle first, HaylenHandle second) noexcept {
    return handler.validate(first, second);
}

ContactFilter2DClient::ContactMaterial LentContactFilter2D::adjust(const ContactFilter2DClient::Contact& contact, const ContactFilter2DClient::ContactMaterial& material) {
    const Simulation2D::Contact received = ContractTypes2D::fromContract(contact);
    ContactListener2D::Settings adjusted = ContractTypes2D::fromContract(material);
    handler.adjust(received, adjusted);
    return ContractTypes2D::toContract(adjusted);
}

} // namespace haylen::physics2d
