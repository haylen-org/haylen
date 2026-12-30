#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/particles/Module3DClient.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/EasingCurve.hpp"
#include "haylen/math/FloatRange.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/particles/ModuleOption.hpp"

namespace haylen::particles3d {

class MeshShape3D;

// Describes how particles of 3D are born, move, look and die, with the words of the emitters of 2D. Angles are in radians, sizes and distances in meters, speeds in meters per second, and every value that takes a range picks one value per particle. The shape, the direction and the areas lie around the emitter with `y` up, and turn with it.
// The cycle of the emitter says how long it emits after its delay: an endless emitter emits until the app stops it and fires each burst once, and an emitter that plays once or loops emits for its duration, firing its bursts at their times, and then stops or starts the cycle again.
struct EmitterConfig3D {
    enum class Cycle : std::uint8_t {
        Endless,
        Once,
        Loop,
    };

    // The shapes of a mesh emit from its surface, from the space inside a closed mesh and along its hard edges.
    enum class Shape : std::uint8_t {
        Point,
        Sphere,
        Hemisphere,
        Box,
        Cone,
        Ring,
        Mesh,
        MeshVolume,
        MeshEdge,
    };

    // Particles leave along the direction, away from the center of the spawn area, toward it, or around the `y` axis of the emitter, each within the spread around that way. The shapes of a mesh leave outward along the normal of the place where the particle is born, or inward against it.
    enum class DirectionMode : std::uint8_t {
        Fixed,
        Outward,
        Inward,
        Tangent,
    };

    // Colors blend into the next color, or hold until the next color starts.
    enum class ColorBlend : std::uint8_t {
        Smooth,
        Steps,
    };

    // A new particle picks its tint at random, in order, or by its moment in the emission cycle.
    enum class TintMode : std::uint8_t {
        Random,
        Cycle,
        CycleTime,
    };

    // Frames play once across the life, loop at the frame rate, loop from a random frame, or stay on one random frame.
    enum class FrameMode : std::uint8_t {
        OverLife,
        Loop,
        LoopRandomStart,
        Random,
    };

    // New particles draw over the older ones, or below them, or the ones nearer to the viewer over the farther ones, which sorts only the particles whose blending depends on the order.
    enum class ParticleOrder : std::uint8_t {
        FarthestFirst,
        OldestFirst,
        NewestFirst,
    };

    // Particles that leave the bounds die, or come back on the other side.
    enum class BoundsMode : std::uint8_t {
        Kill,
        Wrap,
    };

    // The quad of a particle faces the camera, stretches along its velocity while it turns around it toward the camera, lies flat on the ground, or stands upright and turns around `y` toward the camera. The mesh of a particle heads along its velocity with `Velocity`, and tumbles around its axis otherwise.
    enum class Facing : std::uint8_t {
        Camera,
        Velocity,
        Horizontal,
        Vertical,
    };

    struct CountRange {
        std::size_t min = 0;
        std::size_t max = 0;
    };

    // A burst repeats `cycles` times `interval` seconds apart, and each time it fires with the probability, picking a count in its range.
    struct Burst {
        float time = 0.0F;
        CountRange count{};
        int cycles = 1;
        float interval = 0.0F;
        float probability = 1.0F;
    };

    // Cuts the texture into columns and rows of equal frames, read row by row, of which the first `count` play, or all of them when the count is 0.
    struct FrameGrid {
        int columns = 0;
        int rows = 0;
        int count = 0;
    };

    // Noise that pushes particles around, sampled at their positions, scaled by the frequency, and moving with the time at the speed.
    struct Turbulence {
        float strength = 0.0F;
        float frequency = 0.5F;
        float speed = 0.5F;
    };

    // Pulls the particles inside its radius toward its position, harder the closer they get, and removes those that reach the kill radius.
    struct Attractor {
        // The position is relative to the emitter, turning and scaling with it, or a point of the world.
        enum class Space : std::uint8_t {
            Emitter,
            World,
        };

        math::Vec3 position{};
        float strength = 0.0F;
        float radius = 5.0F;
        float killRadius = 0.0F;
        Space space = Space::Emitter;
    };

    // Particles hit a floor at the height `y` over the emitter, the walls of the area around the emitter, the bodies of the physics world that the app gives the emitter, the ground of the heights or the solid of the distance field that it gives the emitter, or, for an emitter on the GPU, the surfaces that a view of the world shows, and then bounce, stick or die. A view knows only the front of its surfaces, so a particle that lies less than `thickness` meters behind one comes out of it and a deeper one goes on behind it. Each hit takes `lifeLoss` of the lifetime. A particle touches a surface at half its size times `sizeScale` from its center, so it rests on its edge, and a scale of 0 makes it collide at its center.
    struct Collision {
        enum class Type : std::uint8_t {
            None,
            Floor,
            Bounds,
            World,
            Heights,
            Field,
            Depth,
        };

        enum class Result : std::uint8_t {
            Bounce,
            Stick,
            Die,
        };

        Type type = Type::None;
        float y = 0.0F;
        math::Box3D area{};
        float bounce = 0.5F;
        float friction = 0.0F;
        Result result = Result::Bounce;
        float lifeLoss = 0.0F;
        float sizeScale = 1.0F;
        float thickness = 0.5F;
    };

    // Spawns the particles of another emitter where particles of this one are born, die, hit something or, at the rate per second, while they live.
    struct SubEmitter {
        enum class Trigger : std::uint8_t {
            Birth,
            Death,
            Collision,
            Alive,
        };

        std::shared_ptr<EmitterConfig3D> config{};
        Trigger trigger = Trigger::Death;
        CountRange count{1, 1};
        float rate = 10.0F;
        float probability = 1.0F;
        float inheritVelocity = 0.0F;
        bool inheritColor = false;
    };

    // Watches a condition of the particles or of the emitter and acts each time it becomes true. The age in seconds, the speed in meters per second and the distance to the emitter in meters belong to each particle, a collision happens to a particle as it hits, and the count of live particles and the time of the emission cycle in seconds belong to the emitter. All but the collision compare with `above` or `below`.
    struct Observer {
        enum class Condition : std::uint8_t {
            Age,
            Speed,
            Collision,
            Count,
            Time,
            Distance,
        };

        enum class Action : std::uint8_t {
            Emit,
            Change,
            Sound,
            Event,
        };

        // Spawns the particles of another emitter where the condition became true, which is the place of the particle, or of the emitter for a condition of the emitter.
        struct Emission {
            std::shared_ptr<EmitterConfig3D> config{};
            CountRange count{1, 1};
            float inheritVelocity = 0.0F;
            bool inheritColor = false;
        };

        // The values that replace those of the emitter from then on, until another observer replaces them or the emitter restarts.
        struct Change {
            std::optional<float> rate{};
            std::optional<math::Vec3> gravity{};
            std::optional<float> damping{};
            std::optional<Turbulence> turbulence{};
            std::optional<bool> emitting{};
        };

        // Plays a sound at the place through the mixer, at most `voices` times in one update.
        struct Sound {
            audio::Sound sound{};
            std::string bus = "sfx";
            float volume = 1.0F;
            float pitch = 1.0F;
            float pitchVariation = 0.0F;
            std::size_t voices = 4;
        };

        // The name that the events of the observer carry.
        std::string name{};
        Condition condition = Condition::Collision;
        std::optional<float> above{};
        std::optional<float> below{};
        Action action = Action::Event;
        Emission emission{};
        Change change{};
        Sound sound{};
    };

    // A point light at the emitter while it has particles, which can waver like a flame and follow the emission cycle or the share of live particles, with its intensity in candela.
    struct Light {
        enum class Fade : std::uint8_t {
            None,
            Cycle,
            Count,
        };

        struct Flicker {
            float speed = 0.0F;
            float amount = 0.0F;
        };

        math::Vec3 offset{};
        float radius = 5.0F;
        math::Color color = math::Color::white();
        float intensity = 100.0F;
        Flicker flicker{};
        Fade fade = Fade::None;
    };

    // A small point light on up to `max` particles, in their color and fading with their alpha, with its intensity in candela.
    struct ParticleLights {
        float radius = 1.0F;
        float intensity = 5.0F;
        std::size_t max = 8;
    };

    // A ribbon that faces the camera through the last `length` positions of each particle, taken over `lifetime` seconds, whose width and colors go from the particle to the end of the ribbon.
    struct ParticleTrail {
        std::size_t length = 0;
        float lifetime = 0.25F;
        float widthStart = 0.05F;
        float widthEnd = 0.0F;
        std::vector<math::Color> colors{math::Color::white(), math::Color::transparent()};
        graphics::Texture texture{};
    };

    // A module of a plugin that the emitter runs in every update, which `Particles3DPlugin::findModule` gives by its name, with the lifetime that ends when the module leaves the registry `haylen.particles3d.Modules3D`. A `.particles3d` file names its modules, which the loader of the effect resolves.
    struct Module {
        std::string name;
        Module3DClient client{};
        core::Lifetime lifetime{};

        // The options that the emitter gives the module by their names, where the module takes its own default for each one that it leaves out.
        std::vector<particles::ModuleOption> options{};
    };

    // The particles move on the CPU, or on the GPU through the compute programs of the particles plugin, where the CPU never reads them, as `ParticleEmitter3D` describes. The effects of the sub-emitters and of the observers simulate where their emitter does.
    enum class Simulation : std::uint8_t {
        Cpu,
        Gpu,
    };

    // The picture of the quads, white without a texture, and the frames of it that play.
    graphics::Texture texture{};
    std::vector<math::Rect2D> frames{};
    FrameGrid frameGrid{};
    FrameMode frameMode = FrameMode::OverLife;
    float frameRate = 10.0F;

    float rate = 20.0F;
    float rateOverDistance = 0.0F;
    std::vector<Burst> bursts{};
    float delay = 0.0F;
    Cycle cycle = Cycle::Endless;
    float duration = 1.0F;
    float prewarm = 0.0F;
    std::size_t maxParticles = 256;
    Simulation simulation = Simulation::Cpu;

    math::FloatRange lifetime{1.0F, 1.0F};
    math::FloatRange speed{1.0F, 1.0F};

    // Eases the speed from its full value at birth to 0 at the end of the life, as `sizeCurve` eases the size, and `spinCurve` does the same for the spin. Without a curve both stay as they are.
    std::optional<math::EasingCurve> speedCurve{};
    math::Vec3 direction{0.0F, 1.0F, 0.0F};
    DirectionMode directionMode = DirectionMode::Fixed;

    // The whole angle of the cone around the direction that particles leave in, up to a full turn for every direction.
    float spread = 0.5F;
    float inheritVelocity = 0.0F;
    math::Vec3 gravity{};

    // The acceleration away from the emitter, and around its `y` axis.
    math::FloatRange radialAcceleration{};
    math::FloatRange tangentialAcceleration{};
    float damping = 0.0F;
    Turbulence turbulence{};
    std::vector<Attractor> attractors{};
    Collision collision{};
    std::optional<math::Box3D> bounds{};
    BoundsMode boundsMode = BoundsMode::Kill;

    math::FloatRange startSize{0.1F, 0.1F};
    math::FloatRange endSize{0.1F, 0.1F};
    std::optional<math::FloatRange> endSizeScale{};
    math::EasingCurve sizeCurve{math::Easing::Type::Linear};

    // The width of a particle over its height, and the seconds of its motion that a quad of the facing `Velocity` stretches over.
    math::FloatRange aspect{1.0F, 1.0F};
    float stretch = 0.0F;
    math::FloatRange rotation{};
    float rotationStep = 0.0F;
    math::FloatRange spin{};
    std::optional<math::EasingCurve> spinCurve{};

    // The axis that the meshes of particles turn around, or an axis at random for each particle.
    std::optional<math::Vec3> rotationAxis{};

    std::vector<math::Color> colors{math::Color::white()};
    std::vector<float> colorTimes{};
    ColorBlend colorBlend = ColorBlend::Smooth;
    std::vector<math::Color> tints{};
    TintMode tintMode = TintMode::Random;

    // The sizes of the spawn area by its shape: the radius in `x` of a sphere, a hemisphere, a cone and a ring, the length in `y` of a cone and the half extents of a box. With `shapeSurface`, a sphere, a hemisphere and a box spawn on their surface alone. The thickness spreads a ring across its tube.
    Shape shape = Shape::Point;
    math::Vec3 shapeSize{};
    math::Quat shapeRotation = math::Quat::identity();
    float shapeThickness = 0.0F;
    bool shapeSurface = false;
    std::shared_ptr<MeshShape3D> shapeMesh{};

    bool localSpace = false;
    ParticleOrder particleOrder = ParticleOrder::FarthestFirst;
    std::vector<SubEmitter> subEmitters{};
    std::vector<Module> modules{};
    std::vector<Observer> observers{};
    ParticleTrail trail{};
    std::optional<Light> light{};
    std::optional<ParticleLights> particleLights{};

    // How the particles draw: as quads by their facing, or as copies of a mesh with materials, one for each submesh. The materials of quads, one made of a surface shader that includes `haylen/3d/particles3d.glsl`, replace the one that the emitter makes of the texture and the options after them.
    Facing facing = Facing::Camera;
    graphics3d::Mesh3D mesh{};
    std::vector<graphics3d::Material3D> materials{};
    graphics3d::Material3D::Blend blend = graphics3d::Material3D::Blend::Normal;
    bool lit = false;
    float softDistance = 0.0F;
    int renderOrder = 0;
    std::uint32_t layers = 0xFFFFFFFFU;
    bool castsShadows = false;
    bool receivesShadows = true;
};

} // namespace haylen::particles3d

namespace haylen::core {

template <> struct EnumNames<haylen::particles3d::EmitterConfig3D::Cycle> : EnumTable<haylen::particles3d::EmitterConfig3D::Cycle> {
    static constexpr std::array<Entry, 3> kNames{{{"endless", Value::Endless}, {"once", Value::Once}, {"loop", Value::Loop}}};
};

template <> struct EnumNames<haylen::particles3d::EmitterConfig3D::Shape> : EnumTable<haylen::particles3d::EmitterConfig3D::Shape> {
    static constexpr std::array<Entry, 9> kNames{{{"point", Value::Point}, {"sphere", Value::Sphere}, {"hemisphere", Value::Hemisphere}, {"box", Value::Box}, {"cone", Value::Cone}, {"ring", Value::Ring}, {"mesh", Value::Mesh}, {"meshVolume", Value::MeshVolume}, {"meshEdge", Value::MeshEdge}}};
};

template <> struct EnumNames<haylen::particles3d::EmitterConfig3D::DirectionMode> : EnumTable<haylen::particles3d::EmitterConfig3D::DirectionMode> {
    static constexpr std::array<Entry, 4> kNames{{{"fixed", Value::Fixed}, {"outward", Value::Outward}, {"inward", Value::Inward}, {"tangent", Value::Tangent}}};
};

template <> struct EnumNames<haylen::particles3d::EmitterConfig3D::ColorBlend> : EnumTable<haylen::particles3d::EmitterConfig3D::ColorBlend> {
    static constexpr std::array<Entry, 2> kNames{{{"smooth", Value::Smooth}, {"steps", Value::Steps}}};
};

template <> struct EnumNames<haylen::particles3d::EmitterConfig3D::TintMode> : EnumTable<haylen::particles3d::EmitterConfig3D::TintMode> {
    static constexpr std::array<Entry, 3> kNames{{{"random", Value::Random}, {"cycle", Value::Cycle}, {"cycleTime", Value::CycleTime}}};
};

template <> struct EnumNames<haylen::particles3d::EmitterConfig3D::FrameMode> : EnumTable<haylen::particles3d::EmitterConfig3D::FrameMode> {
    static constexpr std::array<Entry, 4> kNames{{{"overLife", Value::OverLife}, {"loop", Value::Loop}, {"loopRandomStart", Value::LoopRandomStart}, {"random", Value::Random}}};
};

template <> struct EnumNames<haylen::particles3d::EmitterConfig3D::ParticleOrder> : EnumTable<haylen::particles3d::EmitterConfig3D::ParticleOrder> {
    static constexpr std::array<Entry, 3> kNames{{{"farthestFirst", Value::FarthestFirst}, {"oldestFirst", Value::OldestFirst}, {"newestFirst", Value::NewestFirst}}};
};

template <> struct EnumNames<haylen::particles3d::EmitterConfig3D::BoundsMode> : EnumTable<haylen::particles3d::EmitterConfig3D::BoundsMode> {
    static constexpr std::array<Entry, 2> kNames{{{"kill", Value::Kill}, {"wrap", Value::Wrap}}};
};

template <> struct EnumNames<haylen::particles3d::EmitterConfig3D::Simulation> : EnumTable<haylen::particles3d::EmitterConfig3D::Simulation> {
    static constexpr std::array<Entry, 2> kNames{{{"cpu", Value::Cpu}, {"gpu", Value::Gpu}}};
};

template <> struct EnumNames<haylen::particles3d::EmitterConfig3D::Facing> : EnumTable<haylen::particles3d::EmitterConfig3D::Facing> {
    static constexpr std::array<Entry, 4> kNames{{{"camera", Value::Camera}, {"velocity", Value::Velocity}, {"horizontal", Value::Horizontal}, {"vertical", Value::Vertical}}};
};

template <> struct EnumNames<haylen::particles3d::EmitterConfig3D::Attractor::Space> : EnumTable<haylen::particles3d::EmitterConfig3D::Attractor::Space> {
    static constexpr std::array<Entry, 2> kNames{{{"emitter", Value::Emitter}, {"world", Value::World}}};
};

template <> struct EnumNames<haylen::particles3d::EmitterConfig3D::Collision::Type> : EnumTable<haylen::particles3d::EmitterConfig3D::Collision::Type> {
    static constexpr std::array<Entry, 7> kNames{{{"none", Value::None}, {"floor", Value::Floor}, {"bounds", Value::Bounds}, {"world", Value::World}, {"heights", Value::Heights}, {"field", Value::Field}, {"depth", Value::Depth}}};
};

template <> struct EnumNames<haylen::particles3d::EmitterConfig3D::Collision::Result> : EnumTable<haylen::particles3d::EmitterConfig3D::Collision::Result> {
    static constexpr std::array<Entry, 3> kNames{{{"bounce", Value::Bounce}, {"stick", Value::Stick}, {"die", Value::Die}}};
};

template <> struct EnumNames<haylen::particles3d::EmitterConfig3D::SubEmitter::Trigger> : EnumTable<haylen::particles3d::EmitterConfig3D::SubEmitter::Trigger> {
    static constexpr std::array<Entry, 4> kNames{{{"birth", Value::Birth}, {"death", Value::Death}, {"collision", Value::Collision}, {"alive", Value::Alive}}};
};

template <> struct EnumNames<haylen::particles3d::EmitterConfig3D::Observer::Condition> : EnumTable<haylen::particles3d::EmitterConfig3D::Observer::Condition> {
    static constexpr std::array<Entry, 6> kNames{{{"age", Value::Age}, {"speed", Value::Speed}, {"collision", Value::Collision}, {"count", Value::Count}, {"time", Value::Time}, {"distance", Value::Distance}}};
};

template <> struct EnumNames<haylen::particles3d::EmitterConfig3D::Observer::Action> : EnumTable<haylen::particles3d::EmitterConfig3D::Observer::Action> {
    static constexpr std::array<Entry, 4> kNames{{{"emit", Value::Emit}, {"change", Value::Change}, {"sound", Value::Sound}, {"event", Value::Event}}};
};

template <> struct EnumNames<haylen::particles3d::EmitterConfig3D::Light::Fade> : EnumTable<haylen::particles3d::EmitterConfig3D::Light::Fade> {
    static constexpr std::array<Entry, 3> kNames{{{"none", Value::None}, {"cycle", Value::Cycle}, {"count", Value::Count}}};
};

} // namespace haylen::core
