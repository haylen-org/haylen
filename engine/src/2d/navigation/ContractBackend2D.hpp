#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "haylen/2d/navigation/Backend2D.hpp"
#include "haylen/2d/navigation/Backend2DClient.hpp"

namespace haylen::navigation2d {

// A backend of 2D navigation that a plugin added through `haylen.navigation2d.Backends2D`, whose meshes and crowds reach the plugin through the contract.
class ContractBackend2D final : public Backend2D {
  public:
    // Throws `std::invalid_argument` for a backend without a name.
    explicit ContractBackend2D(Backend2DClient backend);

    [[nodiscard]] std::string_view getName() const noexcept override;
    [[nodiscard]] std::unique_ptr<NavMeshBackend2D> bake(const SourceGeometry2D& source, const NavMeshSettings2D& settings) const override;
    [[nodiscard]] std::unique_ptr<NavMeshBackend2D> decode(std::span<const std::uint8_t> bytes, std::string_view file) const override;

    [[nodiscard]] Backend2DClient getClient() const noexcept {
        return client;
    }

  private:
    // Throws `std::runtime_error` for an answer of the plugin without a mesh.
    [[nodiscard]] std::unique_ptr<NavMeshBackend2D> take(NavMesh2DClient mesh) const;

    Backend2DClient client;
    std::string name;
};

} // namespace haylen::navigation2d
