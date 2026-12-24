#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

#include "haylen/2d/navigation/Backend2D.hpp"

namespace haylen::navigation2d::delaunay {

// The built-in backend of 2D navigation, which builds meshes in tiles with a constrained Delaunay triangulation of the walkable polygons, finds paths for agents of any radius through their triangles and carves obstacles by building their tiles again.
class Backend2D final : public navigation2d::Backend2D {
  public:
    static constexpr std::string_view kName = "delaunay";

    [[nodiscard]] std::string_view getName() const noexcept override {
        return kName;
    }
    [[nodiscard]] std::unique_ptr<navigation2d::NavMeshBackend2D> bake(const SourceGeometry2D& source, const NavMeshSettings2D& settings) const override;
    void bakeAsync(core::JobSystem& jobs, std::shared_ptr<const SourceGeometry2D> source, const NavMeshSettings2D& settings, BakeCallback callback, core::Lifetime owner) const override;
    [[nodiscard]] std::unique_ptr<navigation2d::NavMeshBackend2D> decode(std::span<const std::uint8_t> bytes, std::string_view file) const override;
};

} // namespace haylen::navigation2d::delaunay
