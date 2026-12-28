#include "world/Fixture.hpp"

namespace marble {

bool Fixture::touch(const haylen::physics3d::Body3D&, Marble&) {
    return false;
}

} // namespace marble
