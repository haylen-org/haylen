#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>

#include "haylen/2d/navigation/Backend2DClient.hpp"
#include "haylen/2d/navigation/Backends2DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/ContractRegistry.hpp"
#include "haylen/core/LifetimesClient.hpp"

namespace haylen::core {
class JobSystem;
class PluginCalls;
} // namespace haylen::core

namespace haylen::navigation2d {

class Backend2D;
class BackendRegistry2D;
class LentBackend2D;

// The provider of `haylen.navigation2d.Backends2D`, which adds the backends of plugins to the backends of the plugin `haylen.navigation2d` under their names and lends the backends of the engine, such as the built-in `delaunay`, to the plugins that wrap them. A mesh that a backend made stays usable after the backend leaves.
class Backends2DService final : public Backends2DProvider {
  public:
    explicit Backends2DService(BackendRegistry2D& entries) noexcept;
    ~Backends2DService() override;

    Backends2DService(const Backends2DService&) = delete;
    Backends2DService& operator=(const Backends2DService&) = delete;

    // Takes the owners that the backends are added under and the job system that the lent meshes and crowds work on, once the engine starts the plugin.
    void start(core::LifetimesClient lifetimes, core::JobSystem& jobSystem);

    // Removes the backends that plugins added once the plugin stops.
    void stop() noexcept;

    HaylenHandle add(Backend2DClient backend, HaylenOwner owner) override;
    void remove(HaylenHandle backend) override;
    [[nodiscard]] Backend2DClient find(std::string_view name) override;

  private:
    struct Added {
        std::string name;
        std::shared_ptr<core::PluginCalls> calls;
        core::Connection connection;
    };

    void leave(HaylenHandle backend) noexcept;

    BackendRegistry2D& backends;
    core::JobSystem* jobs = nullptr;
    std::unique_ptr<core::ContractRegistry<Backend2DClient>> registry;
    std::unordered_map<HaylenHandle, Added> added;
    std::unordered_map<const Backend2D*, std::unique_ptr<LentBackend2D>> lent;
};

} // namespace haylen::navigation2d
