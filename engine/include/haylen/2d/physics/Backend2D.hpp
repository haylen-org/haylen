#pragma once

#include <memory>
#include <string_view>

#include "haylen/2d/physics/PhysicsCapabilities2D.hpp"
#include "haylen/2d/physics/Simulation2D.hpp"
#include "haylen/2d/physics/WorldSettings2D.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::physics2d {

// A physics engine that simulates the 2D worlds of the app, which `BackendRegistry2D` holds by name. The built-in backend `box2d` registers the same way a plugin registers one of its own.
class Backend2D {
  public:
    Backend2D() = default;
    virtual ~Backend2D() = default;

    Backend2D(const Backend2D&) = delete;
    Backend2D& operator=(const Backend2D&) = delete;

    [[nodiscard]] virtual std::string_view getName() const noexcept = 0;

    // What the simulations of the backend offer besides the bodies, which is everything for a backend of C++, since a class that derives `Simulation2D` implements every function. A backend of the plugin contract names what it offers.
    [[nodiscard]] virtual PhysicsCapabilities2D getCapabilities() const noexcept;

    // Makes the simulation of a new world with settings that the world checked, which steps on the job system with the threads of the settings, or on the thread that steps it alone with one thread. Throws `std::runtime_error` with a sentence that says what is missing when the backend cannot make another world.
    [[nodiscard]] virtual std::unique_ptr<Simulation2D> createSimulation(const WorldSettings2D& settings, core::JobSystem* jobs) = 0;
};

} // namespace haylen::physics2d
