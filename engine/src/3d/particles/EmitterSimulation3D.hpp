#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "3d/particles/EmissionClock3D.hpp"
#include "3d/particles/EmitterPlace3D.hpp"
#include "3d/particles/GpuEmitter3D.hpp"
#include "3d/particles/GpuSimulation3D.hpp"
#include "3d/particles/ParticleMotion3D.hpp"
#include "3d/particles/ParticleStore3D.hpp"
#include "haylen/3d/particles/EmitterConfig3D.hpp"
#include "haylen/3d/particles/ParticleEmitter3D.hpp"
#include "haylen/3d/particles/PlacedDistanceField3D.hpp"
#include "haylen/3d/particles/PlacedVectorField3D.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/debug/TrackedCount.hpp"
#include "haylen/debug/TrackedObject.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/FloatRange.hpp"
#include "haylen/math/Noise3D.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/particles/TrailClock.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::core {
class JobSystem;
}

namespace haylen::particles3d {

// The particles of one emitter with the emitters of its sub-emitters and observers, which step with it. `ParticleEmitter3D` owns the one of the whole tree and `EmitterView3D` draws it. An emitter that asks for the GPU keeps its particles in a `GpuEmitter3D` and none in its store, and simulates on the CPU on a device that does not run the compute programs.
class EmitterSimulation3D final {
  public:
    // What the observers of a step play and tell. The prewarm steps have none, so an effect that starts in the middle of its life makes no noise.
    struct Sink {
        audio::MixerClient mixer{};
        std::vector<ParticleEmitter3D::Observation>* observations = nullptr;
        std::size_t used = 0;
    };

    // Throws `std::invalid_argument` for a configuration that does not simulate, and for one that asks for the GPU without the simulation of the plugin.
    EmitterSimulation3D(EmitterConfig3D settings, std::uint64_t seedValue, std::shared_ptr<GpuSimulation3D> sharedSimulation = {});
    EmitterSimulation3D(const EmitterSimulation3D&) = delete;
    EmitterSimulation3D& operator=(const EmitterSimulation3D&) = delete;

    // Whether an observer of the configuration, or of an effect inside it, plays a sound.
    [[nodiscard]] static bool playsSounds(const EmitterConfig3D& settings);

    void setConfig(EmitterConfig3D value);
    void setAttractor(std::size_t index, math::Vec3 value);
    void setCollisionWorld(const std::shared_ptr<physics3d::PhysicsWorld3D>& world, std::uint32_t mask);
    void setCollisionHeights(const std::shared_ptr<const HeightField3D>& heights);

    // Throw `std::invalid_argument` for a place or a push that is not finite and for a grip below 0.
    void setCollisionField(const PlacedDistanceField3D& field);
    void setVectorField(const PlacedVectorField3D& field);

    // Moves the emitter with its children, its particles that live in the world and the attractors that stand there.
    void shiftOrigin(const math::DVec3& offset);

    // Whether a compute program that the emitter or an emitter inside it runs still compiles, which holds its time.
    [[nodiscard]] bool isWaiting();

    // Keeps the particles and the emission cycle as they are for an update of the seconds that waits for a program, while the emitter still moves, so the bursts asked for meanwhile inherit its velocity.
    void hold(float deltaSeconds);

    // Goes on after a rest that nobody saw from where the emitter stands, with the particles that it had around it.
    void carry();

    // Whether the emission goes on until the app stops it, the seconds in which the particles take their whole room with those of the children, and whether particles that are born after a turn of the emitter take the same room, as those that fly in every direction from a point or a ball do.
    [[nodiscard]] bool isEndless() const noexcept {
        return emitting && config.cycle != EmitterConfig3D::Cycle::Once;
    }
    [[nodiscard]] float getSettleSeconds() const noexcept;
    [[nodiscard]] bool isSameTurned() const noexcept;

    // The box in the world that holds what the emitter and its children show and light, or nothing while they show nothing.
    [[nodiscard]] std::optional<math::Box3D> getShownBox() const;

    // Runs the bursts that the emitter held, the prewarm time that is still due and then the step.
    void update(float deltaSeconds, core::JobSystem* jobs, Sink& sink);

    // Spawns the particles at once, or before the next step while the emitter waits for a program.
    void burst(std::size_t count);
    void clear() noexcept;
    void restart();

    [[nodiscard]] bool isAlive() const noexcept;

    // The live particles, which an emitter on the GPU counts some frames later.
    [[nodiscard]] std::size_t getCount() const noexcept {
        return gpu ? gpu->getCount() : store.size();
    }

    // Whether a particle may live, which an emitter on the GPU knows without counting.
    [[nodiscard]] bool hasParticles() const noexcept {
        return gpu ? gpu->mayHaveParticles() : store.size() > 0;
    }

    // The particles of an emitter that simulates on the GPU, or null on the CPU.
    [[nodiscard]] GpuEmitter3D* getGpu() const noexcept {
        return gpu.get();
    }

    // A particle of an emitter on the CPU as it moves and draws now, in the world.
    [[nodiscard]] ParticleEmitter3D::Particle describe(std::size_t index) const noexcept;

    // The share of the full light of the emitter at this moment, from its flicker and its fade.
    [[nodiscard]] float getLightStrength() const;

    [[nodiscard]] const EmitterConfig3D& getConfig() const noexcept {
        return config;
    }
    [[nodiscard]] const ParticleStore3D& getStore() const noexcept {
        return store;
    }
    [[nodiscard]] const EmissionClock3D& getClock() const noexcept {
        return clock;
    }
    [[nodiscard]] std::uint32_t getCollisionMask() const noexcept {
        return collisionMask;
    }
    [[nodiscard]] const std::shared_ptr<const HeightField3D>& getCollisionHeights() const noexcept {
        return collisionHeights;
    }
    [[nodiscard]] const PlacedDistanceField3D& getCollisionField() const noexcept {
        return collisionField;
    }
    [[nodiscard]] const PlacedVectorField3D& getVectorField() const noexcept {
        return vectorField;
    }
    [[nodiscard]] math::Vec3 getVelocity() const noexcept {
        return velocity;
    }
    [[nodiscard]] std::span<const math::Vec4> getFrames() const noexcept {
        return frames;
    }

    // Counts the changes of the particles, and those of the configuration that a view builds its surfaces by.
    [[nodiscard]] std::uint64_t getRevision() const noexcept {
        return revision + (gpu ? gpu->getRevision() : 0);
    }
    [[nodiscard]] std::uint64_t getLookRevision() const noexcept {
        return lookRevision;
    }

    // The emitters of the sub-emitters and then those of the observers that emit.
    [[nodiscard]] std::span<const std::shared_ptr<EmitterSimulation3D>> getChildren() const noexcept {
        return children;
    }

    EmitterPlace3D place;
    bool emitting = true;

  private:
    // Where and how a group of particles is born: along the way from one point of the world to another, with a velocity of the world that they inherit and a tint over their colors, over the last `span` seconds before the final `rest` seconds of a step.
    struct Birth {
        math::Vec3 from{};
        math::Vec3 to{};
        math::Vec3 inherited{};
        math::Color tint = math::Color::white();
        float span = 0.0F;
        float rest = 0.0F;
    };

    // A burst that came while the programs of the GPU compiled, with the place and the velocity of the emitter as it was asked for.
    struct HeldBurst {
        std::size_t count = 0;
        math::Vec3 position{};
        math::Vec3 velocity{};
    };

    // Which effect a child plays and where it simulates, so a configuration that keeps both keeps the live particles of the child.
    struct ChildSource {
        std::shared_ptr<EmitterConfig3D> config{};
        bool inheritsColor = false;
        EmitterConfig3D::Simulation simulation = EmitterConfig3D::Simulation::Cpu;

        friend bool operator==(const ChildSource&, const ChildSource&) = default;
    };

    static constexpr float kPrewarmStep = 1.0F / 30.0F;

    // The prewarm steps of an emitter on the GPU, whose dispatches all run in one frame.
    static constexpr float kMaxGpuPrewarmSteps = 120.0F;
    static constexpr std::size_t kParallelGrain = 4096;
    static debug::ObjectCounter& emitterCounter;
    static debug::ObjectCounter& particleCounter;

    // Throws `std::invalid_argument` for a configuration that the emitter cannot simulate.
    void check(const EmitterConfig3D& settings) const;

    // Takes a checked configuration, whose particles stay within what the CPU draws where the device does not run the compute programs.
    void take(EmitterConfig3D settings);

    // Derives what the configuration implies: the frames, the firings of the bursts, the arrays of optional features or the buffers of the GPU, and the emitters of the sub-emitters.
    void prepare();
    void prepareStore();
    void prepareGpu();
    void prepareChildren();
    void prepareModuleViews();
    void resetForces() noexcept;

    // Lets the observers whose changes a new configuration took back make them again while their conditions hold.
    void forgetChanges() noexcept;

    // Gives what moves the particles, on the CPU and on the GPU, the fields of the emitter where they stand now.
    void placeFields();

    // Gives the children the place of this emitter, so their forces and their directions turn and scale with it.
    void placeChildren();

    // Moves the particles that live in the world, with those of the children.
    void moveParticles(const math::DVec3& offset);

    // Takes the velocity of the emitter from the way it moved in the seconds since the update before.
    void measureVelocity(float deltaSeconds) noexcept;
    void step(float deltaSeconds, core::JobSystem* jobs, Sink* sink);
    void stepOnCpu(float deltaSeconds, core::JobSystem* jobs, Sink* sink);
    void stepOnGpu(float deltaSeconds);
    void prewarm();
    void runBurst(const HeldBurst& asked);
    void emit(float deltaSeconds);

    // The emitter as the next dispatches of the GPU see it, with random numbers of their own.
    [[nodiscard]] GpuEmitter3D::Moment getMoment();

    // Gives the sub-emitters the births that the last dispatches of this emitter on the GPU recorded, and those that they record to theirs.
    void spawnChildrenOnGpu();

    // Spawns up to `count` particles, as many as `maxParticles` leaves room for. Each one moves for the time it lived since its birth, so the particles of a long step leave as a stream instead of a clump, and fires the sub-emitters of births where it started.
    void spawn(std::size_t count, const Birth& birth);

    // Spawns one particle, or none and returns `false` when its position or its velocity is past the range of floats.
    [[nodiscard]] bool spawnParticle(math::Vec3 origin, const Birth& birth);
    [[nodiscard]] math::Color pickTint();
    [[nodiscard]] float pick(math::FloatRange range);

    // Runs the modules of the configuration in order over the live particles. Throws `std::logic_error` for a module that left its registry.
    void runModules(float deltaSeconds);
    void runHitTriggers(std::size_t begin);
    void runAliveTriggers(float deltaSeconds);
    void runDeathTriggers();
    void trigger(std::size_t subEmitter, std::size_t index, float lived);
    void sampleTrails(float deltaSeconds);

    // Runs the observers of particles over the ones from `begin` on, and the observers of the emitter.
    void observeParticles(std::size_t begin, Sink* sink);
    void observeEmitter(Sink* sink);
    [[nodiscard]] float getObserved(EmitterConfig3D::Observer::Condition condition, std::size_t index) const noexcept;
    [[nodiscard]] static bool isPast(const EmitterConfig3D::Observer& observer, float value) noexcept;
    void act(std::size_t observer, const ParticleEmitter3D::Particle& seen, Sink* sink);
    void playSound(std::size_t observer, const ParticleEmitter3D::Particle& seen, Sink& sink);
    static void tell(const std::string& name, const ParticleEmitter3D::Particle& seen, Sink& sink);

    std::shared_ptr<GpuSimulation3D> gpuSimulation;
    EmitterConfig3D config;
    std::uint64_t seed = 0;
    math::Random random;
    ParticleStore3D store;
    math::Noise3D noise;
    ParticleMotion3D motion{config, place, store, noise};
    EmissionClock3D clock;
    std::vector<math::Vec4> frames;
    std::unique_ptr<GpuEmitter3D> gpu;
    std::vector<std::shared_ptr<EmitterSimulation3D>> children;
    std::vector<ChildSource> childSources;

    // The child of each observer that emits, among `children`.
    std::vector<std::size_t> observerChildren;

    // What the emitter emits and pushes with now, which starts as the configuration says and which observers change.
    ParticleMotion3D::Forces forces;
    float rate = 0.0F;

    // One bit for each observer whose condition of the emitter holds, and the sounds that each observer played in the step.
    std::uint32_t heldByEmitter = 0;
    std::vector<std::size_t> soundsPlayed;

    // The views of the positions, the velocities, the ages, the lifetimes, the rotations, the spins, both sizes and the tints, which the modules receive, empty without modules.
    std::array<varn::dataview::DataView, 9> moduleViews{};

    // The options of each module in the order that it declares them, and the key by which the modules know the emitter, 0 until it names one.
    std::vector<std::vector<HaylenVec4>> moduleOptions;
    std::uint64_t moduleKey = 0;

    std::shared_ptr<physics3d::PhysicsWorld3D> collisionWorld;
    std::uint32_t collisionMask = ~std::uint32_t{0};
    std::shared_ptr<const HeightField3D> collisionHeights;
    PlacedDistanceField3D collisionField;
    PlacedVectorField3D vectorField;

    std::vector<HeldBurst> heldBursts;

    // The emitter of a sub-emitter that inherits the color of its parent tints every particle it spawns.
    bool inheritsColor = false;
    bool prewarmed = false;
    // The time of the turbulence and the flicker, which an endless emitter counts for months.
    double seconds = 0.0;
    particles::TrailClock trailClock;
    std::size_t spawned = 0;
    std::size_t peakCount = 0;
    math::Vec3 previousPosition{};
    math::Vec3 velocity{};
    std::uint64_t revision = 0;
    std::uint64_t lookRevision = 0;
    debug::TrackedObject tracked{emitterCounter};
    debug::TrackedCount liveParticles{particleCounter};
};

} // namespace haylen::particles3d
