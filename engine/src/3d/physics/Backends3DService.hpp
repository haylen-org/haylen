#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

#include "haylen/3d/physics/Backend3DClient.hpp"
#include "haylen/3d/physics/BackendRegistry3D.hpp"
#include "haylen/3d/physics/Backends3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Owners.hpp"

namespace haylen::core {
class JobSystem;
class PluginCalls;
} // namespace haylen::core

namespace haylen::physics3d {

class LentBackend3D;
class Worlds3DService;

// The provider of `haylen.physics3d.Backends3D`, which adds the backends of plugins to the backends of the plugin `haylen.physics3d` under their names and lends the backends of the engine, such as the built-in `jolt`, to the plugins that wrap them. A backend that leaves destroys the worlds that it simulates first.
class Backends3DService final : public Backends3DProvider {
  public:
    Backends3DService(BackendRegistry3D& registry, Worlds3DService& made) noexcept;
    ~Backends3DService() override;

    Backends3DService(const Backends3DService&) = delete;
    Backends3DService& operator=(const Backends3DService&) = delete;

    // Takes the owners of the kernel, which turn the owners of the backends into their lifetimes, and the job system that the lent backends step on, once the engine starts the plugin.
    void start(const core::Owners& value, core::JobSystem& jobSystem) noexcept {
        owners = value;
        jobs = &jobSystem;
    }

    // Removes the backends that plugins added once the plugin stops.
    void stop() noexcept;

    HaylenHandle add(Backend3DClient backend, HaylenOwner owner) override;
    void remove(HaylenHandle backend) override;
    [[nodiscard]] Backend3DClient find(std::string_view name) override;

  private:
    struct Added {
        std::string name;
        std::shared_ptr<core::PluginCalls> calls;
        core::Connection connection;
        core::Connection ending;
    };

    void leave(HaylenHandle backend) noexcept;

    BackendRegistry3D& backends;
    Worlds3DService& worlds;
    std::optional<core::Owners> owners;
    core::JobSystem* jobs = nullptr;
    std::unordered_map<HaylenHandle, Added> added;
    std::unordered_map<const Backend3D*, std::unique_ptr<LentBackend3D>> lent;
    HaylenHandle next = 1;
};

} // namespace haylen::physics3d
