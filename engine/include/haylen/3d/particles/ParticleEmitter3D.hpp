#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/particles/EmitterConfig3D.hpp"
#include "haylen/3d/particles/PlacedDistanceField3D.hpp"
#include "haylen/3d/particles/PlacedVectorField3D.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::physics3d {
class PhysicsWorld3D;
}

namespace haylen::particles3d {

class EmitterSimulation3D;
class EmitterView3D;
class HeightField3D;
class ParticleKit3D;

// Simulates particles of 3D on the frame thread and draws them as a part of a render world: their quads or meshes as copies of one batch, their trails as one mesh and their lights as lights of the world. Particles live in parallel arrays, so large emitters update in parallel chunks when given the job system, and the features a configuration leaves out cost nothing. The emitters of the sub-emitters and of the observers update and draw with their parent. The emitters that `Particles3DPlugin::makeEmitter` makes share the materials they draw with and play through the mixer of the app, and one made without the plugin simulates alone. An emitter whose configuration asks for the GPU simulates there with its children on a device that runs the compute programs, where the CPU reads none of its particles.
class ParticleEmitter3D final : public graphics3d::RenderWorld3D::Part {
  public:
    // A live particle as it moves and draws now, in the world: its width and height in meters, and its turn in radians.
    struct Particle {
        math::Vec3 position{};
        math::Vec3 velocity{};
        float age = 0.0F;
        float lifetime = 0.0F;
        math::Vec2 size{};
        float rotation = 0.0F;
        math::Color color{};
    };

    // What an observer of the action `Event` saw: its name, and the place, the velocity and the age of the particle, or the emitter with its velocity and the time of its cycle for a condition of the emitter.
    struct Observation {
        std::string name;
        math::Vec3 position{};
        math::Vec3 velocity{};
        float age = 0.0F;
    };

    // Throws `std::invalid_argument` for a configuration that does not simulate, and for an observer that plays a sound or a simulation on the GPU in an emitter without the kit of the plugin, which holds the mixer and the compute programs.
    explicit ParticleEmitter3D(EmitterConfig3D config, std::uint64_t seed = 0, std::shared_ptr<ParticleKit3D> sharedKit = {});
    ~ParticleEmitter3D() override;

    // Moves the particles and emits the new ones. Throws `std::invalid_argument` for a time that is negative or not finite, and `std::logic_error` for particles that collide with a world or with heights that the emitter was not given.
    void update(float deltaSeconds);
    void update(float deltaSeconds, core::JobSystem& jobs);
    void burst(std::size_t count);
    void clear() noexcept;

    // Clears every particle, takes back what the observers changed and starts the emission cycle again after its delay. The prewarm time runs on the next update, from the emitter position at that moment.
    void restart();

    // Where the particles simulate now, which is the CPU for an emitter that asks for the GPU on a device that does not run the compute programs.
    [[nodiscard]] EmitterConfig3D::Simulation getSimulation() const noexcept;

    // The live particles, whose count arrives some frames later while they simulate on the GPU.
    [[nodiscard]] std::size_t getCount() const noexcept;

    // The positions of the live particles in the world, or in the space of the emitter for an emitter of `localSpace`. Throws `std::logic_error` for an emitter that simulates on the GPU.
    [[nodiscard]] std::span<const math::Vec3> getPositions() const;

    // The live particle at an index from 0 to the count, in the order particles were born. Throws `std::out_of_range` for an index past the count, and `std::logic_error` for an emitter that simulates on the GPU.
    [[nodiscard]] Particle getParticle(std::size_t index) const;

    // An emitter is alive while it emits, while it waits for its delay, or while it or its sub-emitters have particles.
    [[nodiscard]] bool isAlive() const noexcept;
    [[nodiscard]] double getCycleTime() const noexcept;
    [[nodiscard]] const EmitterConfig3D& getConfig() const noexcept;

    // Takes another configuration and keeps the live particles, up to the new `maxParticles`. An emitter that goes to the GPU or back starts without particles, as one on the GPU does whose particles, particle lights or sub-emitters need other room. Throws as the constructor does and keeps the old one then.
    void setConfig(EmitterConfig3D value);

    // Moves an attractor of the configuration, in the space it was given in. Throws `std::out_of_range` for an index past the attractors.
    void setAttractor(std::size_t index, math::Vec3 value);

    // Gives the emitter and its sub-emitters the bodies of a physics world whose categories the mask holds to collide with, the ground of a height field, or the solid of a distance field, and keeps them alive while it uses them. A place that is not finite throws `std::invalid_argument`.
    void setCollisionWorld(std::shared_ptr<physics3d::PhysicsWorld3D> world, std::uint32_t mask = ~std::uint32_t{0});
    void setCollisionHeights(std::shared_ptr<const HeightField3D> heights);
    [[nodiscard]] std::uint32_t getCollisionMask() const noexcept;
    [[nodiscard]] const std::shared_ptr<const HeightField3D>& getCollisionHeights() const noexcept;
    void setCollisionField(const PlacedDistanceField3D& field);
    [[nodiscard]] const PlacedDistanceField3D& getCollisionField() const noexcept;

    // Pushes the particles of the emitter and its sub-emitters with a vector field, or no longer with one that holds none. Throws `std::invalid_argument` for numbers that are not finite and a grip below 0.
    void setVectorField(const PlacedVectorField3D& field);
    [[nodiscard]] const PlacedVectorField3D& getVectorField() const noexcept;

    // The position, scale and rotation apply to particles as they are born: the scale multiplies the spawn area, speeds, sizes, gravity and accelerations, and the rotation turns the direction and the spawn area. Particles of `localSpace` follow the position and the rotation while they live. The setters throw `std::invalid_argument` for numbers that are not finite, a scale below 0 and a rotation of length 0.
    [[nodiscard]] math::Vec3 getPosition() const noexcept;
    void setPosition(math::Vec3 value);
    [[nodiscard]] math::Quat getRotation() const noexcept;
    void setRotation(const math::Quat& value);
    [[nodiscard]] float getScale() const noexcept;
    void setScale(float value);

    // Whether the emitter spawns particles, while the ones it has live on.
    [[nodiscard]] bool isEmitting() const noexcept;
    void setEmitting(bool value) noexcept;

    // Tells what the observers of the action `Event` saw in an update, all of it in one call at the end of the update. The list belongs to the emitter, so a slot copies what it keeps.
    core::Signal<std::span<const Observation>> observed;

    void prepare(graphics3d::RenderWorld3D& world) override;
    void see(const graphics3d::RenderWorld3D::View& seen) override;
    [[nodiscard]] bool owns(graphics3d::MeshInstance3D instance) const noexcept override;

    // Moves the particles with the place they stand at, which the render world that holds them calls as its origin moves.
    void shiftOrigin(const math::DVec3& offset) override;
    void leave(graphics3d::RenderWorld3D& world) noexcept override;

  private:
    // The emitters of a system hold their time together, and a component whose node comes on again starts from where the node stands.
    friend class ParticleSystem3D;
    friend class ParticlesComponent3D;

    // Throws `std::logic_error` for an emitter whose particles the CPU does not hold.
    void requireCpuParticles() const;

    // Throws `std::invalid_argument` for a configuration that plays sounds in an emitter without a mixer.
    void requireSounds(const EmitterConfig3D& config) const;

    // Whether a compute program that the emitter or its sub-emitters run still compiles.
    [[nodiscard]] bool isWaiting();

    // Moves the emitter by the time, or keeps it as it is while it holds its time.
    void step(float deltaSeconds, core::JobSystem* jobs, bool holds);

    // Goes on after a rest from where the emitter stands, so the way it went meanwhile spawns nothing and gives no velocity.
    void hold();

    // Goes on after a rest that nobody saw from where it stands, with the particles that it had around it.
    void carry();

    // Whether what still plays goes on until the app stops it, the seconds in which the particles take their whole room, whether particles born after a turn take the same room, the count of the changes that code asked for and the box in the world that holds what shows.
    [[nodiscard]] bool isEndless() const noexcept;
    [[nodiscard]] float getSettleSeconds() const noexcept;
    [[nodiscard]] bool isSameTurned() const noexcept;
    [[nodiscard]] std::uint64_t getChanges() const noexcept;
    [[nodiscard]] std::optional<math::Box3D> getShownBox() const;

    std::shared_ptr<ParticleKit3D> kit;
    std::unique_ptr<EmitterSimulation3D> simulation;
    std::unique_ptr<EmitterView3D> view;

    // Counts what code asked for that changes where the particles show, such as a burst or a new configuration.
    std::uint64_t changes = 0;

    // The rows of the last batch of observations, which the next one reuses.
    std::vector<Observation> observations;
};

} // namespace haylen::particles3d
