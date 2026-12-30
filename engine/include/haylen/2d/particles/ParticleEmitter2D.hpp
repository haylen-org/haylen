#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "haylen/2d/graphics/DistanceField2D.hpp"
#include "haylen/2d/graphics/SpriteInstance2D.hpp"
#include "haylen/2d/particles/EmitterConfig2D.hpp"
#include "haylen/2d/particles/GpuSimulation2D.hpp"
#include "haylen/2d/particles/Ribbon2D.hpp"
#include "haylen/2d/physics/RayBatch2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/debug/TrackedCount.hpp"
#include "haylen/debug/TrackedObject.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/EasingCurve.hpp"
#include "haylen/math/FloatRange.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Noise2D.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/particles/TrailClock.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::core {
class JobSystem;
}

namespace haylen::graphics2d {
class Renderer2D;
}

namespace haylen::physics2d {
class PhysicsWorld2D;
}

namespace haylen::particles2d {

class GpuEmitter2D;

// Simulates particles on the frame thread and draws them in one batch. Particles live in parallel arrays, so large emitters update in parallel chunks when given the job system, and the features a configuration leaves out cost nothing. The modules of plugins that the configuration names change the particles after they moved, through views of those arrays that the emitter makes once for each configuration. The emitters of the sub-emitters update and draw with their parent. An emitter whose `simulation` is `gpu` keeps its particles on the GPU of the simulation it takes, where `GpuSimulation2D` moves and draws them and the CPU never reads them, holds its time and its bursts until the programs of the GPU compiled in the background, and simulates on the CPU on a device without that simulation, as `getSimulation` tells.
class ParticleEmitter2D final {
    // The emitters of a system hold their time together, and a component whose node comes on again starts from where the node stands.
    friend class ParticleSystem2D;
    friend class ParticlesComponent2D;

  public:
    // The most particles that an emitter holds.
    static constexpr std::size_t kMaxParticles = 1000000;

    // A live particle as it moves and draws now: its place in the world, its velocity, its age and lifetime, and the sprite it draws as.
    struct Particle {
        math::Vec2 position{};
        math::Vec2 velocity{};
        float age = 0.0F;
        float lifetime = 0.0F;
        graphics2d::SpriteInstance2D sprite;
    };

    // Throws `std::invalid_argument` for a configuration that does not simulate, and for one that asks for the simulation `gpu` without the GPU simulation of the particles plugin.
    explicit ParticleEmitter2D(EmitterConfig2D settings, std::uint64_t seed = 0, std::shared_ptr<GpuSimulation2D> gpu = {});

    ParticleEmitter2D(const ParticleEmitter2D&) = delete;
    ParticleEmitter2D& operator=(const ParticleEmitter2D&) = delete;
    ParticleEmitter2D(ParticleEmitter2D&&) noexcept;
    ParticleEmitter2D& operator=(ParticleEmitter2D&&) noexcept;
    ~ParticleEmitter2D();

    void burst(std::size_t count);

    // Moves the particles and spawns new ones. Throws `std::invalid_argument` for a time that is negative or not finite and while the position, the scale or the rotation is not finite.
    void update(float deltaSeconds);
    void update(float deltaSeconds, core::JobSystem& jobs);
    void draw(graphics2d::Renderer2D& renderer) const;
    void clear() noexcept;

    // Clears every particle and starts the emission cycle again after its delay. The prewarm time runs on the next update, from the emitter position at that moment.
    void restart();

    // The count of live particles, which an emitter on the GPU learns from reads of the GPU that arrive some frames later.
    [[nodiscard]] std::size_t getCount() const noexcept {
        return gpuParticles ? getGpuCount() : particles.positions.size();
    }

    // Where the emitter simulates its particles, which is the CPU for an emitter that asks for the GPU on a device without the GPU simulation.
    [[nodiscard]] EmitterConfig2D::Simulation getSimulation() const noexcept;

    // Live particle positions are in world space, or relative to the emitter position for local space emitters. Throws `std::logic_error` for an emitter that simulates on the GPU, whose particles the CPU never reads.
    [[nodiscard]] std::span<const math::Vec2> getPositions() const;

    // Returns the live particle at an index from 0 to the count, in the order particles were born. Throws `std::out_of_range` for an index past the count and `std::logic_error` for an emitter that simulates on the GPU.
    [[nodiscard]] Particle getParticle(std::size_t index) const;

    // The area of the world that the emitter draws into: its particles with their trails and lights, its own light and those of its sub-emitters, which is empty while it draws nothing. An emitter that simulates on the GPU answers nothing while it may have particles, since the CPU never reads them.
    [[nodiscard]] std::optional<math::Rect2D> getDrawnArea() const;

    // An emitter is alive while it emits, while it waits for its delay, or while it or its sub-emitters have particles.
    [[nodiscard]] bool isAlive() const noexcept;
    [[nodiscard]] double getCycleTime() const noexcept {
        return time;
    }
    [[nodiscard]] const EmitterConfig2D& getConfig() const noexcept {
        return config;
    }
    void setConfig(EmitterConfig2D value);

    // Moves an attractor of the configuration, in the space it was given in.
    void setAttractor(std::size_t index, math::Vec2 value);

    // Replaces the points of the polygon and polyline shapes, such as the path of a bolt that changes every frame.
    void setShapePoints(std::vector<math::Vec2> points);

    // The categories of the bodies that the particles hit.
    struct CollisionWorldOptions {
        std::uint32_t mask = ~std::uint32_t{0};
    };

    // Gives world collision the shapes of a physics world whose categories the mask holds, or none, and keeps the world alive while it uses it. The sub-emitters take the same.
    void setCollisionWorld(std::shared_ptr<physics2d::PhysicsWorld2D> world, const CollisionWorldOptions& options = kDefaultCollisionWorld);

    // Gives field collision the shapes of a distance field in world coordinates, or none, and keeps the field alive while it uses it. The sub-emitters take the same. The particles read the field on the threads of the step, so it builds again only between steps.
    void setCollisionField(std::shared_ptr<const graphics2d::DistanceField2D> field);

    // The position, scale, rotation and mirror apply to particles as they are born: the scale multiplies the spawn area, speeds, sizes, gravity and accelerations, and the rotation turns the direction, the spawn area and the particles. A mirrored emitter swaps left and right before it turns: the direction, the spawn area, the rotation, the spin and the picture of its particles, its bounds, its attractors and its light, and the gravity of a local space, while the gravity of the world stays. The scale, the rotation and the mirror reach the sub-emitters too.
    math::Vec2 position{};
    float scale = 1.0F;
    float rotation = 0.0F;
    bool mirrored = false;
    bool emitting = true;

  private:
    static const CollisionWorldOptions kDefaultCollisionWorld;

    struct Particles {
        std::vector<math::Vec2> positions;
        std::vector<math::Vec2> velocities;
        std::vector<float> ages;
        std::vector<float> lifetimes;
        std::vector<float> startSizes;
        std::vector<float> endSizes;
        std::vector<float> rotations;
        std::vector<float> spins;
        std::vector<float> radial;
        std::vector<float> tangential;
        std::vector<std::uint8_t> flags;

        // The arrays of optional features stay empty when the configuration leaves the feature out.
        std::vector<math::Color> tints;
        std::vector<float> aspects;
        std::vector<std::uint32_t> frames;

        // The trail of each particle takes a block of points, the newest first.
        std::vector<math::Vec2> trails;
        std::vector<std::uint16_t> trailCounts;

        template <typename Visit> void forEachArray(Visit&& visit);
    };

    // A burst that came while the programs of the GPU compiled, with the place and the velocity it spawns with once they did.
    struct HeldBurst {
        std::size_t count = 0;
        math::Vec2 position{};
        math::Vec2 velocity{};
    };

    // One firing of a burst, which repeats every interval for its cycles.
    struct Firing {
        float time = 0.0F;
        std::size_t burst = 0;
    };

    // Where a new particle starts relative to the emitter, the angle it leaves at and, for image shapes, the pixel it took.
    struct Spawn {
        math::Vec2 offset{};
        float angle = 0.0F;
        std::size_t pixel = 0;
    };

    // A particle that hit something stops when it sticks, and reports the hit to the collision sub-emitters of its step. A particle keeps the mirror of the emitter it was born from.
    static constexpr std::uint8_t kStuck = 1;
    static constexpr std::uint8_t kHit = 2;
    static constexpr std::uint8_t kMirrored = 4;

    // A particle that left the bounds came back on the other side in this step, so nothing lies on the way between where it was and where it is.
    static constexpr std::uint8_t kWrapped = 8;

    // Hits slower than this only stop a particle that bounces against the surface, so particles that rest on a floor neither bounce nor report hits, while particles that stick or die do so at any speed.
    static constexpr float kRestingSpeed = 30.0F;
    static constexpr float kPrewarmStep = 1.0F / 30.0F;
    static constexpr float kMaxPrewarm = 60.0F;
    static constexpr float kMinimumCycle = 0.001F;
    static constexpr std::int64_t kMaxFirings = 65536;
    static constexpr std::int64_t kMaxFrames = 65536;
    static constexpr std::size_t kMaxTrailLength = 64;
    static constexpr std::size_t kMaxTrailPoints = 1000000;
    static constexpr std::size_t kMaxParticleLights = 1024;
    // A spread of the whole circle, up to the rounding of a value that a person wrote.
    static constexpr float kFullSpread = math::Math::kTau - 0.001F;

    // A plane tilted by a right angle lies edge on to the viewer.
    static constexpr float kMaxTilt = 1.5708F;
    static constexpr std::size_t kParallelGrain = 4096;
    static debug::ObjectCounter& emitterCounter;
    static debug::ObjectCounter& particleCounter;

    static void validate(const EmitterConfig2D& settings);
    static void validateBursts(const EmitterConfig2D& settings);
    static void validateMotion(const EmitterConfig2D& settings);
    static void validateLook(const EmitterConfig2D& settings);
    static void validateShape(const EmitterConfig2D& settings);
    static void validateModules(const EmitterConfig2D& settings);

    // Derives what the configuration implies: the frames, the firings of the bursts, the weights of the spawn area, the arrays of optional features and the emitters of the sub-emitters.
    void prepare();
    void prepareShape();
    void prepareSubEmitters(const std::vector<EmitterConfig2D::SubEmitter>& previous);

    // The particles that one step emits: its bursts at the position, then its rate and its distance along the segment the emitter moved, which spread over `span` seconds before the final `rest` seconds of the step.
    struct Emission {
        std::size_t bursts = 0;
        std::size_t spread = 0;
        float span = 0.0F;
        float rest = 0.0F;
    };

    // Spawns up to `count` particles, as many as `maxParticles` leaves room for, spread along the segment the emitter moved this step, with the velocity they inherit and a tint over their colors. Their births spread evenly over the last `span` seconds before the final `rest` seconds of the step, and each one moves for the time it lived since, so particles of a long step leave as a stream instead of a clump. Each new particle fires the sub-emitters of births where it started.
    void spawn(std::size_t count, math::Vec2 from, math::Vec2 to, math::Vec2 inherited, math::Color tint, float span, float rest);
    void spawnParticle(math::Vec2 origin, math::Vec2 inherited, math::Color tint);
    [[nodiscard]] Spawn pickSpawn();
    [[nodiscard]] math::Vec2 pickShapePoint(std::size_t& pixel);
    [[nodiscard]] math::Color pickTint(std::size_t pixel);

    // Whether a compute program that the emitter or its sub-emitters run still compiles.
    [[nodiscard]] bool isWaiting();

    // Keeps the emitter as it is for an update that waits for a program or as it goes on after a rest, so the way it went meanwhile spawns nothing and gives no velocity.
    void hold() noexcept;

    // Goes on after a rest that nobody saw from where the emitter stands, with the particles that it had around it, and the `turn` that it made meanwhile.
    void carry(float turn) noexcept;
    void moveParticles(math::Vec2 offset) noexcept;

    // Turns the pictures of the particles, and for a `whole` plume also their places and their motion around a point of the world.
    void turnParticles(math::Vec2 around, float turn, bool whole) noexcept;

    // Whether the particles look the same whichever way the emitter turns, since they leave a point or a round shape in all directions, and whether they turn with it as a whole, since nothing in the world acts on them.
    [[nodiscard]] bool isSameTurned() const noexcept;
    [[nodiscard]] bool turnsWhole() const noexcept;

    // Whether the emission goes on until the app stops it, and the seconds in which the particles take their whole room, with those of the sub-emitters.
    [[nodiscard]] bool isEndless() const noexcept {
        return emitting && config.cycle != EmitterConfig2D::Cycle::Once;
    }
    [[nodiscard]] float getSettleSeconds() const noexcept;

    void requireStep(float deltaSeconds) const;
    void advance(float deltaSeconds, core::JobSystem* jobs);
    void prewarm();
    void step(float deltaSeconds, core::JobSystem* jobs);
    void placeChildren() noexcept;

    // Makes the views of the arrays that the modules change, over the memory that the arrays keep for `maxParticles`, so an update makes none.
    void prepareModuleViews();

    // Throws `std::logic_error` with a sentence that names the module for one that left its registry.
    static void requireModule(const EmitterConfig2D::Module& module);

    // Runs the modules of the configuration in order over the live particles on the CPU.
    void runModules(float deltaSeconds);

    void emit(float deltaSeconds);
    [[nodiscard]] Emission planEmission(float deltaSeconds);

    // The share of the emission cycle that the tints of the cycle time pick by, where the tints of an endless emitter take turns every second.
    [[nodiscard]] float getCycleProgress() const noexcept;

    // Throws `std::invalid_argument` for a configuration that asks for the GPU without a GPU simulation.
    void requireSimulation(const EmitterConfig2D& settings) const;

    // Takes the configuration on the GPU, or drops the particles of the GPU for an emitter that simulates on the CPU.
    [[nodiscard]] bool prepareGpu();
    void writeGpuInputs();
    [[nodiscard]] std::size_t getGpuCount() const noexcept;
    void placeOnGpu() const;
    void stepGpu(float deltaSeconds);
    void burstGpu(const HeldBurst& burst);
    void spawnGpuBirths(const GpuEmitter2D& parent, std::size_t subEmitter);
    void simulate(float deltaSeconds, std::size_t begin, std::size_t end) noexcept;
    void collide(std::size_t index, math::Vec2 contact, math::Vec2 normal) noexcept;
    // Casts the moves of the particles from `begin` on, from the positions of `previousPositions`, which line up with them.
    void collideWithWorld(std::size_t begin);
    void removeExpired();

    // Fires the sub-emitters of the hits of the particles from `begin` on, and the ones that spawn while their particles live.
    void runHitTriggers(std::size_t begin);
    void runAliveTriggers(float deltaSeconds);
    void trigger(std::size_t subEmitter, std::size_t index, float lived);
    void sampleTrails(float deltaSeconds);

    // Returns how many particles the bursts that the cycle time reached since the last call spawn.
    [[nodiscard]] double takeBursts();
    [[nodiscard]] float pick(math::FloatRange range);
    [[nodiscard]] std::size_t pick(EmitterConfig2D::CountRange range);
    [[nodiscard]] math::Color colorAt(float life) const noexcept;
    [[nodiscard]] math::Color particleColor(std::size_t index) const noexcept;
    [[nodiscard]] math::Rect2D frameAt(std::size_t index, float life) const noexcept;
    [[nodiscard]] float sizeAt(std::size_t index, float life) const noexcept;

    // The distance from the center of a particle at which it touches what it collides with.
    [[nodiscard]] float getContactRadius(std::size_t index, float life) const noexcept;
    [[nodiscard]] bool castsRays() const noexcept;

    // Fails for a world whose backend lacks what the particles read of it.
    static void requireWorld(const physics2d::PhysicsWorld2D& world, bool onGpu);
    [[nodiscard]] graphics2d::SpriteInstance2D spriteAt(std::size_t index) const noexcept;

    // The width and the height of the sprite of a particle, stretched along its motion.
    [[nodiscard]] math::Vec2 spriteSizeAt(std::size_t index, float life) const noexcept;
    [[nodiscard]] math::Vec2 getVelocity(std::size_t index) const noexcept;
    [[nodiscard]] static float easeDown(const std::optional<math::EasingCurve>& curve, float life) noexcept;

    // The emitter position in the space of the particles, which is the origin for local space emitters.
    [[nodiscard]] math::Vec2 getCenter() const noexcept;

    // The point of the world that particle positions are relative to, the emitter position for local space emitters.
    [[nodiscard]] math::Vec2 getOrigin() const noexcept;

    // Negative for a mirrored emitter, whose turns run the other way.
    [[nodiscard]] float getSide() const noexcept;

    // Swaps the left and the right of a point, an angle or an area around the emitter while it is mirrored.
    [[nodiscard]] math::Vec2 mirror(math::Vec2 point) const noexcept;
    [[nodiscard]] float mirror(float angle) const noexcept;
    [[nodiscard]] math::Rect2D mirror(const math::Rect2D& area) const noexcept;
    [[nodiscard]] math::Vec2 placeOnPlane(math::Vec2 at) const noexcept;

    // The point of the simulation that `placeOnPlane` lays at a point, so what another emitter hands over in the world stays where it draws. A plane edge on to the viewer has no such point and keeps the one it is given.
    [[nodiscard]] math::Vec2 liftFromPlane(math::Vec2 placed) const noexcept;
    void drawTrails(graphics2d::Renderer2D& renderer) const;
    void drawLights(graphics2d::Renderer2D& renderer) const;

    EmitterConfig2D config;
    std::uint64_t seed = 0;
    std::shared_ptr<GpuSimulation2D> simulation;
    std::unique_ptr<GpuEmitter2D> gpuParticles;
    math::Random random;
    math::Noise2D noise;
    Particles particles;
    std::vector<math::Rect2D> frames;
    std::vector<Firing> firings;
    std::vector<HeldBurst> heldBursts;
    std::vector<float> shapeWeights;
    std::vector<std::unique_ptr<ParticleEmitter2D>> children;
    mutable std::vector<graphics2d::SpriteInstance2D> instances;
    mutable std::vector<math::Vec2> trailLine;
    mutable std::vector<float> trailPlaces;
    mutable Ribbon2D ribbon;

    // The views of the positions, the velocities, the ages, the lifetimes, the rotations, the spins, both sizes and the tints, which the modules receive, empty without modules.
    std::array<varn::dataview::DataView, 9> moduleViews{};

    // The options of each module in the order that it declares them, and the key by which the modules know the emitter, 0 until it names one.
    std::vector<std::vector<HaylenVec4>> moduleOptions;
    std::uint64_t moduleKey = 0;

    // The positions before the step, which world collision casts rays from, and then the positions where the particles of the step were born.
    std::vector<math::Vec2> previousPositions;
    physics2d::RayBatch2D rays;
    std::shared_ptr<physics2d::PhysicsWorld2D> collisionWorld;
    std::uint32_t collisionMask = ~std::uint32_t{0};
    std::shared_ptr<const graphics2d::DistanceField2D> collisionField;

    bool usesTints = false;
    bool usesAspects = false;
    float flatten = 1.0F;
    bool usesFrameStarts = false;
    bool usesHits = false;

    // The emitter of a sub-emitter that inherits the color of its parent tints every particle it spawns.
    bool inheritsColor = false;
    float emitDebt = 0.0F;
    float distanceDebt = 0.0F;
    // An endless emitter runs for days, so its clocks keep the precision of their first second.
    double time = 0.0;
    double clock = 0.0;
    float delayLeft = 0.0F;
    particles::TrailClock trailClock;
    std::size_t nextBurst = 0;

    // Counts what code asked for that changes where the particles show, such as a burst or a new configuration.
    std::uint64_t changes = 0;
    std::size_t spawned = 0;
    std::size_t peakCount = 0;
    math::Vec2 previousPosition{};
    math::Vec2 velocity{};
    bool prewarmed = false;
    debug::TrackedObject tracked{emitterCounter};
    debug::TrackedCount liveParticles{particleCounter};
};

} // namespace haylen::particles2d
