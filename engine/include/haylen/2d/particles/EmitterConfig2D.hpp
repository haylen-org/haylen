#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/graphics/DrawOrder2D.hpp"
#include "haylen/2d/lighting/Light2D.hpp"
#include "haylen/2d/particles/Module2DClient.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/EasingCurve.hpp"
#include "haylen/math/FloatRange.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/particles/ModuleOption.hpp"

namespace haylen::particles2d {

class ImageShape2D;

// Describes how particles are born, move, look and die. Directions, spreads and rotations are in radians, sizes and distances in world units, and every value that takes a range picks one value per particle.
// The cycle of the emitter says how long it emits after its delay: an endless emitter emits until the app stops it and fires each burst once, and an emitter that plays once or loops emits for its duration, firing its bursts at their times, and then stops or starts the cycle again.
struct EmitterConfig2D {
    enum class Cycle : std::uint8_t {
        Endless,
        Once,
        Loop,
    };

    enum class Shape : std::uint8_t {
        Point,
        Circle,
        Ring,
        Rectangle,
        Cone,
        Ellipse,
        RectangleEdge,
        Arc,
        Polygon,
        Polyline,
        Image,
    };

    // Particles leave along the direction and spread, or away from the center of the spawn area, toward it, or along its outline, with the spread around that angle.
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

    // New particles draw on top of the older ones, or below them.
    enum class ParticleOrder : std::uint8_t {
        OldestFirst,
        NewestFirst,
    };

    // Particles that leave the bounds die, or come back on the other side.
    enum class BoundsMode : std::uint8_t {
        Kill,
        Wrap,
    };

    // The particles move on the CPU, or on the GPU through the compute programs of the particles plugin, where the CPU never reads them, as `ParticleEmitter2D` describes.
    enum class Simulation : std::uint8_t {
        Cpu,
        Gpu,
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
        float frequency = 0.01F;
        float speed = 0.5F;
    };

    // Pulls the particles inside its radius toward its position, harder the closer they get, and removes those that reach the kill radius.
    struct Attractor {
        // The position is relative to the emitter, turning and scaling with it, or a point of the world.
        enum class Space : std::uint8_t {
            Emitter,
            World,
        };

        math::Vec2 position{};
        float strength = 0.0F;
        float radius = 100.0F;
        float killRadius = 0.0F;
        Space space = Space::Emitter;
    };

    // Particles hit a floor at `y` below the emitter, the walls of the area around the emitter, the shapes of the physics world the app gives the emitter or the shapes of the distance field it gives the emitter, and then bounce, stick or die. A distance field checks where each particle ends its step, so a particle that crosses a shape thinner than its move in one step passes through it. Each hit takes `lifeLoss` of the lifetime. A particle touches a surface at half its size times `sizeScale` from its center, so it rests on its edge, and a scale of 0 makes it collide at its center.
    struct Collision {
        enum class Type : std::uint8_t {
            None,
            Floor,
            Bounds,
            World,
            Field,
        };

        enum class Result : std::uint8_t {
            Bounce,
            Stick,
            Die,
        };

        Type type = Type::None;
        float y = 0.0F;
        math::Rect2D area{};
        float bounce = 0.5F;
        float friction = 0.0F;
        Result result = Result::Bounce;
        float lifeLoss = 0.0F;
        float sizeScale = 1.0F;
    };

    // Spawns the particles of another emitter where particles of this one are born, die, hit something or, at the rate per second, while they live.
    struct SubEmitter {
        enum class Trigger : std::uint8_t {
            Birth,
            Death,
            Collision,
            Alive,
        };

        std::shared_ptr<EmitterConfig2D> config{};
        Trigger trigger = Trigger::Death;
        CountRange count{1, 1};
        float rate = 10.0F;
        float probability = 1.0F;
        float inheritVelocity = 0.0F;
        bool inheritColor = false;
    };

    // A light of lit canvases at the emitter while it has particles, which can waver like a flame and follow the emission cycle or the share of live particles.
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

        lighting2d::Light2D::Type type = lighting2d::Light2D::Type::Point;
        math::Vec2 offset{};
        float radius = 160.0F;
        math::Color color = math::Color::white();
        float intensity = 1.0F;
        Flicker flicker{};
        Fade fade = Fade::None;
    };

    // A small light of lit canvases on up to `max` particles, in their color and fading with their alpha.
    struct ParticleLights {
        float radius = 24.0F;
        float intensity = 0.5F;
        std::size_t max = 16;
    };

    // A ribbon through the last `length` positions of each particle, taken over `lifetime` seconds, whose width and colors go from the particle to the end of the ribbon.
    struct ParticleTrail {
        std::size_t length = 0;
        float lifetime = 0.25F;
        float widthStart = 6.0F;
        float widthEnd = 0.0F;
        std::vector<math::Color> colors{math::Color::white(), math::Color::transparent()};
        graphics::Texture texture{};
    };

    // A module of a plugin that the emitter runs in every update, which `Particles2DPlugin::findModule` gives by its name, with the lifetime that ends when the module leaves the registry `haylen.particles2d.Modules2D`. A `.particles2d` file names its modules, which the loader of the effect resolves.
    struct Module {
        std::string name;
        Module2DClient client{};
        core::Lifetime lifetime{};

        // The options that the emitter gives the module by their names, where the module takes its own default for each one that it leaves out.
        std::vector<particles::ModuleOption> options{};
    };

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
    math::FloatRange speed{50.0F, 100.0F};

    // Eases the speed from its full value at birth to 0 at the end of the life, as `sizeCurve` eases the size, and `spinCurve` does the same for the spin. Without a curve both stay as they are.
    std::optional<math::EasingCurve> speedCurve{};
    float direction = -1.5707964F;
    DirectionMode directionMode = DirectionMode::Fixed;
    float spread = 0.5F;
    float inheritVelocity = 0.0F;
    math::Vec2 gravity{};
    math::FloatRange radialAcceleration{};
    math::FloatRange tangentialAcceleration{};
    float damping = 0.0F;
    Turbulence turbulence{};
    std::vector<Attractor> attractors{};
    Collision collision{};
    std::optional<math::Rect2D> bounds{};
    BoundsMode boundsMode = BoundsMode::Kill;

    math::FloatRange startSize{16.0F, 16.0F};
    math::FloatRange endSize{16.0F, 16.0F};
    std::optional<math::FloatRange> endSizeScale{};
    math::EasingCurve sizeCurve{math::Easing::Type::Linear};
    math::FloatRange aspect{1.0F, 1.0F};
    float stretch = 0.0F;
    math::FloatRange rotation{};
    float rotationStep = 0.0F;
    float tilt = 0.0F;
    bool alignToVelocity = false;
    math::FloatRange spin{};
    std::optional<math::EasingCurve> spinCurve{};

    std::vector<math::Color> colors{math::Color::white()};
    std::vector<float> colorTimes{};
    ColorBlend colorBlend = ColorBlend::Smooth;
    std::vector<math::Color> tints{};
    TintMode tintMode = TintMode::Random;

    Shape shape = Shape::Point;
    math::Vec2 shapeSize{};
    float shapeAngle = 0.0F;
    math::FloatRange shapeArc{0.0F, 6.2831855F};
    std::vector<math::Vec2> shapePoints{};
    float shapeThickness = 0.0F;
    std::shared_ptr<ImageShape2D> shapeImage{};
    bool colorFromImage = false;

    bool localSpace = false;
    float pixelSnap = 0.0F;
    ParticleOrder particleOrder = ParticleOrder::OldestFirst;
    std::vector<SubEmitter> subEmitters{};
    std::vector<Module> modules{};
    ParticleTrail trail{};
    std::optional<Light> light{};
    std::optional<ParticleLights> particleLights{};
    graphics2d::DrawOrder2D order{};
};

} // namespace haylen::particles2d

namespace haylen::core {

template <> struct EnumNames<haylen::particles2d::EmitterConfig2D::Shape> : EnumTable<haylen::particles2d::EmitterConfig2D::Shape> {
    static constexpr std::array<Entry, 11> kNames{{{"point", Value::Point}, {"circle", Value::Circle}, {"ring", Value::Ring}, {"rectangle", Value::Rectangle}, {"cone", Value::Cone}, {"ellipse", Value::Ellipse}, {"rectangleEdge", Value::RectangleEdge}, {"arc", Value::Arc}, {"polygon", Value::Polygon}, {"polyline", Value::Polyline}, {"image", Value::Image}}};
};

template <> struct EnumNames<haylen::particles2d::EmitterConfig2D::DirectionMode> : EnumTable<haylen::particles2d::EmitterConfig2D::DirectionMode> {
    static constexpr std::array<Entry, 4> kNames{{{"fixed", Value::Fixed}, {"outward", Value::Outward}, {"inward", Value::Inward}, {"tangent", Value::Tangent}}};
};

template <> struct EnumNames<haylen::particles2d::EmitterConfig2D::Cycle> : EnumTable<haylen::particles2d::EmitterConfig2D::Cycle> {
    static constexpr std::array<Entry, 3> kNames{{{"endless", Value::Endless}, {"once", Value::Once}, {"loop", Value::Loop}}};
};

template <> struct EnumNames<haylen::particles2d::EmitterConfig2D::ColorBlend> : EnumTable<haylen::particles2d::EmitterConfig2D::ColorBlend> {
    static constexpr std::array<Entry, 2> kNames{{{"smooth", Value::Smooth}, {"steps", Value::Steps}}};
};

template <> struct EnumNames<haylen::particles2d::EmitterConfig2D::TintMode> : EnumTable<haylen::particles2d::EmitterConfig2D::TintMode> {
    static constexpr std::array<Entry, 3> kNames{{{"random", Value::Random}, {"cycle", Value::Cycle}, {"cycleTime", Value::CycleTime}}};
};

template <> struct EnumNames<haylen::particles2d::EmitterConfig2D::FrameMode> : EnumTable<haylen::particles2d::EmitterConfig2D::FrameMode> {
    static constexpr std::array<Entry, 4> kNames{{{"overLife", Value::OverLife}, {"loop", Value::Loop}, {"loopRandomStart", Value::LoopRandomStart}, {"random", Value::Random}}};
};

template <> struct EnumNames<haylen::particles2d::EmitterConfig2D::ParticleOrder> : EnumTable<haylen::particles2d::EmitterConfig2D::ParticleOrder> {
    static constexpr std::array<Entry, 2> kNames{{{"oldestFirst", Value::OldestFirst}, {"newestFirst", Value::NewestFirst}}};
};

template <> struct EnumNames<haylen::particles2d::EmitterConfig2D::Simulation> : EnumTable<haylen::particles2d::EmitterConfig2D::Simulation> {
    static constexpr std::array<Entry, 2> kNames{{{"cpu", Value::Cpu}, {"gpu", Value::Gpu}}};
};

template <> struct EnumNames<haylen::particles2d::EmitterConfig2D::BoundsMode> : EnumTable<haylen::particles2d::EmitterConfig2D::BoundsMode> {
    static constexpr std::array<Entry, 2> kNames{{{"kill", Value::Kill}, {"wrap", Value::Wrap}}};
};

template <> struct EnumNames<haylen::particles2d::EmitterConfig2D::Attractor::Space> : EnumTable<haylen::particles2d::EmitterConfig2D::Attractor::Space> {
    static constexpr std::array<Entry, 2> kNames{{{"emitter", Value::Emitter}, {"world", Value::World}}};
};

template <> struct EnumNames<haylen::particles2d::EmitterConfig2D::Collision::Type> : EnumTable<haylen::particles2d::EmitterConfig2D::Collision::Type> {
    static constexpr std::array<Entry, 5> kNames{{{"none", Value::None}, {"floor", Value::Floor}, {"bounds", Value::Bounds}, {"world", Value::World}, {"field", Value::Field}}};
};

template <> struct EnumNames<haylen::particles2d::EmitterConfig2D::Collision::Result> : EnumTable<haylen::particles2d::EmitterConfig2D::Collision::Result> {
    static constexpr std::array<Entry, 3> kNames{{{"bounce", Value::Bounce}, {"stick", Value::Stick}, {"die", Value::Die}}};
};

template <> struct EnumNames<haylen::particles2d::EmitterConfig2D::SubEmitter::Trigger> : EnumTable<haylen::particles2d::EmitterConfig2D::SubEmitter::Trigger> {
    static constexpr std::array<Entry, 4> kNames{{{"birth", Value::Birth}, {"death", Value::Death}, {"collision", Value::Collision}, {"alive", Value::Alive}}};
};

template <> struct EnumNames<haylen::particles2d::EmitterConfig2D::Light::Fade> : EnumTable<haylen::particles2d::EmitterConfig2D::Light::Fade> {
    static constexpr std::array<Entry, 3> kNames{{{"none", Value::None}, {"cycle", Value::Cycle}, {"count", Value::Count}}};
};

} // namespace haylen::core
