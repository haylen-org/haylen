#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "haylen/2d/navigation/Backend2D.hpp"
#include "haylen/2d/navigation/Backend2DClient.hpp"
#include "haylen/2d/navigation/NavMesh2DClient.hpp"
#include "haylen/2d/navigation/NavigationCapabilities2D.hpp"
#include "haylen/core/PluginCalls.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::navigation2d {

// A backend of 2D navigation that a plugin added through `haylen.navigation2d.Backends2D`, whose meshes and crowds reach the plugin through the contract.
class ContractBackend2D final : public Backend2D {
  public:
    // Throws `std::invalid_argument` for a backend without a name, and for one whose reader of files does not match its capabilities.
    ContractBackend2D(Backend2DClient backend, core::JobSystem& jobSystem);

    [[nodiscard]] std::string_view getName() const noexcept override;
    [[nodiscard]] NavigationCapabilities2D getCapabilities() const noexcept override;

    // A mesh whose functions do not match the capabilities of the backend throws `core::ContractError` with what to change.
    [[nodiscard]] std::unique_ptr<NavMeshBackend2D> bake(const SourceGeometry2D& source, const NavMeshSettings2D& settings) const override;
    [[nodiscard]] std::unique_ptr<NavMeshBackend2D> decode(std::span<const std::uint8_t> bytes, std::string_view file) const override;

    [[nodiscard]] Backend2DClient getClient() const noexcept {
        return client;
    }

    // The calls of the workers inside the plugin, which its registry closes as the entry leaves.
    [[nodiscard]] const std::shared_ptr<core::PluginCalls>& getCalls() const noexcept {
        return calls;
    }

  private:
    // Takes a mesh that the plugin made, on the thread that made it, and releases one that it refuses on the frame thread, as every mesh.
    [[nodiscard]] std::unique_ptr<NavMeshBackend2D> hold(NavMesh2DClient mesh) const;

    Backend2DClient client;
    core::JobSystem* jobs;
    std::shared_ptr<core::PluginCalls> calls = std::make_shared<core::PluginCalls>("The 2D navigation backend of a plugin");
    std::string name;
    std::string described;
    NavigationCapabilities2D capabilities;
};

} // namespace haylen::navigation2d
