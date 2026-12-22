#include "support/NavMeshBackends3D.hpp"

#include "3d/navigation/recast/Backend3D.hpp"

namespace haylen::test {

const navigation3d::Backend3D& NavMeshBackends3D::getRecast() {
    static const navigation3d::recast::Backend3D& backend = *new navigation3d::recast::Backend3D();
    return backend;
}

} // namespace haylen::test
