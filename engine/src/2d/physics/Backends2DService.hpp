#pragma once

#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>

#include "haylen/2d/physics/Backend2DClient.hpp"
#include "haylen/2d/physics/BackendRegistry2D.hpp"
#include "haylen/2d/physics/Backends2DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractRegistry.hpp"
#include "haylen/core/LifetimesClient.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::physics2d {

class LentBackend2D;
class Shapes2DService;
class Worlds2DService;

// The provider of `haylen.physics2d.Backends2D`, which adds the backends of plugins to the backends of the plugin `haylen.physics2d` under their names and lends the backends of the engine, such as the built-in `box2d`, to the plugins that wrap them. A backend that leaves destroys the worlds that it simulates first.
class Backends2DService final : public Backends2DProvider {
  public:
    Backends2DService(BackendRegistry2D& registry, Worlds2DService& made, Shapes2DService& lender) noexcept;
    ~Backends2DService() override;

    Backends2DService(const Backends2DService&) = delete;
    Backends2DService& operator=(const Backends2DService&) = delete;

    // Takes the owners that the backends are added under and the job system that the lent backends step on, once the engine starts the plugin.
    void start(core::LifetimesClient lifetimes, core::JobSystem& jobSystem);

    // Removes the backends that plugins added once the plugin stops.
    void stop() noexcept;

    [[nodiscard]] HaylenHandle add(Backend2DClient backend, HaylenOwner owner) override;
    void remove(HaylenHandle backend) override;
    [[nodiscard]] Backend2DClient find(std::string_view name) override;

  private:
    void leave(HaylenHandle backend) noexcept;

    BackendRegistry2D& backends;
    Worlds2DService& worlds;
    Shapes2DService& shapes;
    core::JobSystem* jobs = nullptr;
    std::unique_ptr<core::ContractRegistry<Backend2DClient>> registry;
    std::unordered_map<HaylenHandle, std::string> names;
    std::map<std::string, std::unique_ptr<LentBackend2D>, std::less<>> lent;
};

} // namespace haylen::physics2d
