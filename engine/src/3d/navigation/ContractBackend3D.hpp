#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "haylen/3d/navigation/Backend3D.hpp"
#include "haylen/3d/navigation/Backend3DClient.hpp"
#include "haylen/3d/navigation/NavMesh3DClient.hpp"
#include "haylen/3d/navigation/NavigationCapabilities3D.hpp"
#include "haylen/core/PluginCalls.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::navigation3d {

// A backend of 3D navigation that a plugin added through `haylen.navigation3d.Backends3D`, whose meshes and crowds reach the plugin through the contract.
class ContractBackend3D final : public Backend3D {
  public:
    // Throws `std::invalid_argument` for a backend without a name, and for one whose reader of files does not match its capabilities.
    ContractBackend3D(Backend3DClient backend, core::JobSystem& jobSystem);

    [[nodiscard]] std::string_view getName() const noexcept override;
    [[nodiscard]] NavigationCapabilities3D getCapabilities() const noexcept override;

    // A mesh whose functions do not match the capabilities of the backend throws `core::ContractError` with what to change.
    [[nodiscard]] std::unique_ptr<NavMeshBackend3D> bake(const SourceGeometry3D& source, const NavMeshSettings3D& settings) const override;
    [[nodiscard]] std::unique_ptr<NavMeshBackend3D> decode(std::span<const std::uint8_t> bytes, std::string_view file) const override;

    [[nodiscard]] Backend3DClient getClient() const noexcept {
        return client;
    }

    // The calls of the workers inside the plugin, which its registry closes as the entry leaves.
    [[nodiscard]] const std::shared_ptr<core::PluginCalls>& getCalls() const noexcept {
        return calls;
    }

  private:
    // Takes a mesh that the plugin made, on the thread that made it, and releases one that it refuses on the frame thread, as every mesh.
    [[nodiscard]] std::unique_ptr<NavMeshBackend3D> hold(NavMesh3DClient mesh) const;

    Backend3DClient client;
    core::JobSystem* jobs;
    std::shared_ptr<core::PluginCalls> calls = std::make_shared<core::PluginCalls>("The 3D navigation backend of a plugin");
    std::string name;
    std::string described;
    NavigationCapabilities3D capabilities;
};

} // namespace haylen::navigation3d
