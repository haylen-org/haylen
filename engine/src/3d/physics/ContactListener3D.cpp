#include "haylen/3d/physics/ContactListener3D.hpp"

namespace haylen::physics3d {

bool ContactListener3D::validate(const Body3D&, const Body3D&) {
    return true;
}

void ContactListener3D::adjust(const ContactEvent3D&, Settings&) {}

} // namespace haylen::physics3d
