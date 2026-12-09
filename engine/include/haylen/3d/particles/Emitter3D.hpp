#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/FloatRange.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {
class RenderWorld3D;
}

namespace haylen::particles3d {

// Simulates 3D particles on the CPU and draws them as the copies of one batch of a mesh instance, in one draw call, with the particle surface shader of the engine, which turns each copy into a quad that faces the camera, lit or unlit and soft where it meets the ground. Particles live in parallel arrays with room for the most particles of the options, so updates and writes allocate nothing. Positions are in meters and speeds in meters per second.
class Emitter3D final {
  public:
    // The shape that new particles start in, around the position of the emitter and turned by its rotation: a point, the volume of a sphere or of its upper half of `radius`, a box of `size`, a cone around `+y` of `angle` from its axis whose base has `radius`, or a ring of `radius` on the plane `x`, `z`. Particles leave along `+y` from a point, a box and a ring, along the cone in a cone, and away from the center in a sphere.
    enum class Shape : std::uint8_t {
        Point,
        Sphere,
        Hemisphere,
        Box,
        Cone,
        Ring,
    };

    // Whether particles stay where they were born as the emitter moves, `world`, or move with the emitter, `local`.
    enum class Space : std::uint8_t {
        World,
        Local,
    };

    // A burst of `count` particles `time` seconds into the cycle, which repeats `cycles` times every `interval` seconds.
    struct Burst {
        float time = 0.0F;
        std::size_t count = 10;
        int cycles = 1;
        float interval = 0.0F;
    };

    // How the emitter emits and how its particles move and look. The cycle of the emitter lasts `duration` seconds and starts again when it loops, `rate` particles leave each second while it emits, and its bursts fire in each cycle. Each particle lives for a lifetime picked in its range, leaves at a speed picked in its range, falls by `gravity`, slows by the share `drag` of its speed each second and takes the share `inheritVelocity` of the velocity of the emitter. Its size in meters goes from its start size to its end size and its color in sRGB from the start color to the end color over its life, and it turns from its rotation by its spin in radians per second around the line of sight.
    struct Options {
        std::size_t maxParticles = 1000;
        float duration = 5.0F;
        bool looping = true;
        float rate = 10.0F;
        std::vector<Burst> bursts{};
        Shape shape = Shape::Point;
        float radius = 0.5F;
        math::Vec3 size{1.0F, 1.0F, 1.0F};
        float angle = 0.4F;
        Space space = Space::World;
        math::FloatRange lifetime{1.0F, 1.0F};
        math::FloatRange speed{1.0F, 1.0F};
        math::Vec3 gravity{};
        float drag = 0.0F;
        float inheritVelocity = 0.0F;
        math::FloatRange startSize{0.1F, 0.1F};
        math::FloatRange endSize{0.1F, 0.1F};
        math::FloatRange rotation{0.0F, 0.0F};
        math::FloatRange spin{0.0F, 0.0F};
        math::Color startColor{1.0F, 1.0F, 1.0F, 1.0F};
        math::Color endColor{1.0F, 1.0F, 1.0F, 0.0F};
    };

    // The most particles of one emitter, which a batch draws in one call.
    static constexpr std::size_t kMaxParticles = 65536;

    // Throws `std::invalid_argument` as `setOptions` does. The seed picks every random choice, so two emitters of one seed and the same updates move the same.
    explicit Emitter3D(Options value, std::uint64_t seed = 0);

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // Throws `std::invalid_argument` for more than `kMaxParticles` or no particles, numbers that are not finite, a duration that is not above 0, a rate, radius, size, angle, drag, speed, lifetime, size or burst time below 0, a lifetime that is not above 0, an angle past a right angle, a range whose minimum lies above its maximum, a burst of fewer than 1 cycle, more than one cycle without an interval above 0 and colors that are not finite. Particles alive keep what they picked.
    void setOptions(Options value);

    // Spawns particles at once, as many as `maxParticles` leaves room for.
    void burst(std::size_t count);

    // Moves the cycle by the seconds, emits, moves every particle and removes the particles whose life ended. Throws `std::invalid_argument` for a time that is negative or not finite.
    void update(float deltaSeconds);

    void clear() noexcept;

    // Clears every particle and starts the cycle again.
    void restart() noexcept;

    [[nodiscard]] std::size_t getCount() const noexcept {
        return positions.size();
    }

    // Whether the emitter emits, still has bursts to fire in its cycle or has particles.
    [[nodiscard]] bool isAlive() const noexcept;

    [[nodiscard]] float getCycleTime() const noexcept {
        return time;
    }

    // The live particle positions, in the world or relative to the emitter by its space, in the order the particles were born.
    [[nodiscard]] std::span<const math::Vec3> getPositions() const noexcept {
        return positions;
    }

    // Makes the particles the copies of the batch of the instance, each a matrix that places, sizes and turns a quad of the particle surface shader and a tint of its color, and sets the transform of the instance to the place of the emitter for a local space and to the identity for the world. With the eye of the camera, the copies sort from the farthest to the nearest, so blended particles cover each other in order. Throws as `RenderWorld3D::setBatch` does.
    void writeTo(graphics3d::RenderWorld3D& world, graphics3d::MeshInstance3D instance, std::optional<math::Vec3> eye = {});

    // The quad that the particle surface shader draws each particle as: one meter wide from `-0.5` to `0.5` along `x` and `y`, facing `+z`, with normals and texture coordinates.
    [[nodiscard]] static graphics3d::MeshData3D makeQuad();

    // The place and turn of the emitter in the world, which particles take as they are born, and whether it emits.
    math::Vec3 position{};
    math::Quat rotation = math::Quat::identity();
    bool emitting = true;

  private:
    void validate(const Options& value) const;
    void spawn(std::size_t count, math::Vec3 inherited);
    [[nodiscard]] std::pair<math::Vec3, math::Vec3> pickSpawn();
    [[nodiscard]] float pick(math::FloatRange range);
    [[nodiscard]] std::size_t takeBursts(float from, float to) const;
    void removeExpired();

    Options options;
    math::Random random;
    float time = 0.0F;
    float rateCarry = 0.0F;
    std::optional<math::Vec3> lastPosition{};

    std::vector<math::Vec3> positions;
    std::vector<math::Vec3> velocities;
    std::vector<float> ages;
    std::vector<float> lifetimes;
    std::vector<float> startSizes;
    std::vector<float> endSizes;
    std::vector<float> rotations;
    std::vector<float> spins;

    // What the batch takes, kept between writes.
    std::vector<float> matrices;
    std::vector<float> tints;
    std::vector<std::pair<float, std::uint32_t>> order;
};

} // namespace haylen::particles3d

namespace haylen::core {

template <> struct EnumNames<haylen::particles3d::Emitter3D::Shape> {
    using Value = haylen::particles3d::Emitter3D::Shape;
    static constexpr std::array<std::pair<std::string_view, Value>, 6> kNames{{{"point", Value::Point}, {"sphere", Value::Sphere}, {"hemisphere", Value::Hemisphere}, {"box", Value::Box}, {"cone", Value::Cone}, {"ring", Value::Ring}}};
    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::particles3d::Emitter3D::Space> {
    using Value = haylen::particles3d::Emitter3D::Space;
    static constexpr std::array<std::pair<std::string_view, Value>, 2> kNames{{{"world", Value::World}, {"local", Value::Local}}};
    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
