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
#include "haylen/core/Connection.hpp"

namespace haylen::core {
class JobSystem;
class LifetimesService;
} // namespace haylen::core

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

    // Takes the owners of the kernel, which turn the owners of the backends into their lifetimes, and the job system that the lent backends step on, once the engine starts the plugin.
    void start(core::LifetimesService& owners, core::JobSystem& jobSystem) noexcept {
        lifetimes = &owners;
        jobs = &jobSystem;
    }

    // Removes the backends that plugins added once the plugin stops.
    void stop() noexcept;

    [[nodiscard]] HaylenHandle add(Backend2DClient backend, HaylenOwner owner) override;
    void remove(HaylenHandle backend) override;
    [[nodiscard]] Backend2DClient find(std::string_view name) override;

  private:
    struct Added {
        std::string name;
        core::Connection ending;
    };

    void leave(HaylenHandle backend) noexcept;

    BackendRegistry2D& backends;
    Worlds2DService& worlds;
    Shapes2DService& shapes;
    core::LifetimesService* lifetimes = nullptr;
    core::JobSystem* jobs = nullptr;
    std::unordered_map<HaylenHandle, Added> added;
    std::map<std::string, std::unique_ptr<LentBackend2D>, std::less<>> lent;
    HaylenHandle next = 1;
};

} // namespace haylen::physics2d
