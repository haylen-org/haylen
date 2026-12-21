#include "haylen/2d/physics/ContactListener2D.hpp"

namespace haylen::physics2d {

bool ContactListener2D::validate(const Body2D&, const Body2D&) {
    return true;
}

void ContactListener2D::adjust(const ContactEvent2D&, Settings&) {}

} // namespace haylen::physics2d
