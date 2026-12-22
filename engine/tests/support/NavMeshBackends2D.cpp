#include "support/NavMeshBackends2D.hpp"

#include "2d/navigation/delaunay/Backend2D.hpp"

namespace haylen::test {

const navigation2d::Backend2D& NavMeshBackends2D::getDelaunay() {
    static const navigation2d::delaunay::Backend2D& backend = *new navigation2d::delaunay::Backend2D();
    return backend;
}

} // namespace haylen::test
