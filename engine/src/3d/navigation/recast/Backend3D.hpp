#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

#include "haylen/3d/navigation/Backend3D.hpp"

namespace haylen::navigation3d::recast {

// The built-in backend of 3D navigation, which bakes meshes in tiles with Recast, walks them with Detour and carves obstacles with the tile cache. This header holds nothing of Recast, so the rest of the engine reaches the backend without its headers.
class Backend3D final : public navigation3d::Backend3D {
  public:
    static constexpr std::string_view kName = "recast";

    [[nodiscard]] std::string_view getName() const noexcept override {
        return kName;
    }
    [[nodiscard]] std::unique_ptr<navigation3d::NavMeshBackend3D> bake(const SourceGeometry3D& source, const NavMeshSettings3D& settings) const override;
    void bakeAsync(core::JobSystem& jobs, std::shared_ptr<const SourceGeometry3D> source, const NavMeshSettings3D& settings, BakeCallback callback, core::Lifetime owner) const override;
    [[nodiscard]] std::unique_ptr<navigation3d::NavMeshBackend3D> decode(std::span<const std::uint8_t> bytes, std::string_view file) const override;
};

} // namespace haylen::navigation3d::recast
