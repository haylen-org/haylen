#include "3d/physics/LentContactFilter3D.hpp"

#include "3d/physics/ContractTypes3D.hpp"

namespace haylen::physics3d {

bool LentContactFilter3D::validate(HaylenHandle first, HaylenHandle second) noexcept {
    return handler.validate(first, second);
}

ContactFilter3DClient::ContactMaterial LentContactFilter3D::adjust(const ContactFilter3DClient::Contact& contact, const ContactFilter3DClient::ContactMaterial& material) {
    const Simulation3D::Event received = ContractTypes3D::fromContract(contact);
    ContactListener3D::Settings adjusted = ContractTypes3D::fromContract(material);
    handler.adjust(received, adjusted);
    return ContractTypes3D::toContract(adjusted);
}

} // namespace haylen::physics3d
