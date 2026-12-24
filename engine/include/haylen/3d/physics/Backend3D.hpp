#pragma once

#include <memory>
#include <string_view>

#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/PhysicsCapabilities3D.hpp"
#include "haylen/3d/physics/Simulation3D.hpp"
#include "haylen/3d/physics/SoftBodyShape3D.hpp"
#include "haylen/3d/physics/WorldSettings3D.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::physics3d {

// A physics engine that simulates the 3D worlds of the app, which `BackendRegistry3D` holds by name. The built-in backend `jolt` registers the same way a plugin registers one of its own. The jobs that build shapes hold the backend, so one that leaves the registry goes with the last of them.
class Backend3D : public std::enable_shared_from_this<Backend3D> {
  public:
    Backend3D() = default;
    virtual ~Backend3D() = default;

    Backend3D(const Backend3D&) = delete;
    Backend3D& operator=(const Backend3D&) = delete;

    [[nodiscard]] virtual std::string_view getName() const noexcept = 0;

    // What the simulations of the backend offer besides the bodies, which is everything for a backend of C++, since a class that derives `Simulation3D` implements every function. A backend of the plugin contract names what it offers.
    [[nodiscard]] virtual PhysicsCapabilities3D getCapabilities() const noexcept;

    // Makes the simulation of a new world with settings that the world checked, which steps on the job system with the threads of the settings, or on the thread that steps it alone without a job system. Throws `std::runtime_error` with a sentence that says what is missing when the device cannot run the backend.
    [[nodiscard]] virtual std::unique_ptr<Simulation3D> createSimulation(const WorldSettings3D& settings, core::JobSystem* jobs) = 0;

    // Checks the settings and makes a shape that the worlds of this backend share. A backend makes shapes on any thread, since a shape belongs to no world, so heavy shapes such as meshes build on the task pool. Throws `std::invalid_argument` as `CollisionShape3D::Settings::validate` does, and with a sentence that says what to change when the backend cannot hold the shape, such as a mesh too large for it.
    [[nodiscard]] std::shared_ptr<const CollisionShape3D> createShape(const CollisionShape3D::Settings& settings) const;

    // Checks the settings and makes a template of soft bodies that the worlds of this backend share, on any thread as a shape is made, so a large cloth builds on the task pool. Throws `std::invalid_argument` as `SoftBodyShape3D::Settings::validate` does.
    [[nodiscard]] std::shared_ptr<const SoftBodyShape3D> createSoftBodyShape(const SoftBodyShape3D::Settings& settings) const;

  protected:
    // Makes a shape from settings that `createShape` checked, on any thread.
    [[nodiscard]] virtual std::shared_ptr<const CollisionShape3D> buildShape(const CollisionShape3D::Settings& settings) const = 0;
    [[nodiscard]] virtual std::shared_ptr<const SoftBodyShape3D> buildSoftBodyShape(const SoftBodyShape3D::Settings& settings) const = 0;
};

} // namespace haylen::physics3d
