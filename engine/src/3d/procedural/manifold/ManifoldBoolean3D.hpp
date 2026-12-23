#pragma once

#include <cstdint>

#include "haylen/3d/procedural/Boolean3DProvider.hpp"

namespace manifold {
class Manifold;
}

namespace haylen::procedural3d::manifold {

// The boolean of closed meshes built on Manifold, which finds every crossing of two solids by predicates that agree with each other, so sides that lie on one plane and corners that touch give a closed mesh too. The same solids give the same bits on every platform, which the order of the triangles of the library keeps without threads.
class ManifoldBoolean3D final : public Boolean3DProvider {
  public:
    void combine(const Boolean3DClient::Solid& first, const Boolean3DClient::Solid& second, Boolean3DClient::Operation operation, HaylenSink points, HaylenSink faces) override;

  private:
    // Turns a solid into one of the library, whose faces name their triangles from the number of the first one. Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for a solid that the library refuses.
    [[nodiscard]] static ::manifold::Manifold take(const Boolean3DClient::Solid& solid, std::uint64_t firstTriangle);
    [[nodiscard]] static ::manifold::Manifold apply(const ::manifold::Manifold& first, const ::manifold::Manifold& second, Boolean3DClient::Operation operation);
};

} // namespace haylen::procedural3d::manifold
