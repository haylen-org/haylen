#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "haylen/3d/navigation/Backend3D.hpp"
#include "haylen/3d/navigation/Backend3DClient.hpp"

namespace haylen::navigation3d {

// A backend of 3D navigation that a plugin added through `haylen.navigation3d.Backends3D`, whose meshes and crowds reach the plugin through the contract.
class ContractBackend3D final : public Backend3D {
  public:
    // Throws `std::invalid_argument` for a backend without a name.
    explicit ContractBackend3D(Backend3DClient backend);

    [[nodiscard]] std::string_view getName() const noexcept override;
    [[nodiscard]] std::unique_ptr<NavMeshBackend3D> bake(const SourceGeometry3D& source, const NavMeshSettings3D& settings) const override;
    [[nodiscard]] std::unique_ptr<NavMeshBackend3D> decode(std::span<const std::uint8_t> bytes, std::string_view file) const override;

    [[nodiscard]] Backend3DClient getClient() const noexcept {
        return client;
    }

  private:
    // Throws `std::runtime_error` for an answer of the plugin without a mesh.
    [[nodiscard]] std::unique_ptr<NavMeshBackend3D> take(NavMesh3DClient mesh) const;

    Backend3DClient client;
    std::string name;
};

} // namespace haylen::navigation3d
