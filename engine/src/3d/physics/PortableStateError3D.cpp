#include "haylen/3d/physics/PortableStateError3D.hpp"

namespace haylen::physics3d {

PortableStateError3D::PortableStateError3D(Problem rule) : std::invalid_argument(describe(rule)), problem(rule) {}

std::string PortableStateError3D::describe(Problem rule) {
    if (rule == Problem::World) {
        return "The portable state holds other bodies or joints than this 3D world. Restore it into a world that holds the same bodies and joints, made in the same order, such as a world that loads the same level and adds the same objects.";
    }

    return "The portable state of a 3D world is damaged or was not made by this version of Haylen.";
}

} // namespace haylen::physics3d
