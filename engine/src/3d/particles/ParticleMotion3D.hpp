#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "3d/particles/EmitterPlace3D.hpp"
#include "3d/particles/ParticleStore3D.hpp"
#include "haylen/3d/particles/EmitterConfig3D.hpp"
#include "haylen/3d/particles/PlacedDistanceField3D.hpp"
#include "haylen/3d/particles/PlacedVectorField3D.hpp"
#include "haylen/3d/physics/RayBatch3D.hpp"
#include "haylen/math/Noise3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {
class PhysicsWorld3D;
}

namespace haylen::particles3d {

class HeightField3D;

// Moves the particles of an emitter: the forces on them, the curves of their speed and spin, what they hit and the bounds they leave. It reads the configuration, the place and the noise of the emitter that made it.
class ParticleMotion3D final {
  public:
    // The forces that an observer may change while the emitter plays.
    struct Forces {
        math::Vec3 gravity{};
        float damping = 0.0F;
        EmitterConfig3D::Turbulence turbulence{};
    };

    ParticleMotion3D(const EmitterConfig3D& settings, const EmitterPlace3D& emitterPlace, ParticleStore3D& particles, const math::Noise3D& field) noexcept : config(settings), place(emitterPlace), store(particles), noise(field) {}

    ParticleMotion3D(const ParticleMotion3D&) = delete;
    ParticleMotion3D& operator=(const ParticleMotion3D&) = delete;

    void setCollisionWorld(std::shared_ptr<physics3d::PhysicsWorld3D> world, std::uint32_t mask) noexcept;
    void setCollisionHeights(std::shared_ptr<const HeightField3D> heights) noexcept;
    void setCollisionField(const PlacedDistanceField3D& value) noexcept;
    void setVectorField(const PlacedVectorField3D& value) noexcept;

    // Throws `std::logic_error` for a configuration that collides with a world, with heights or with a field that nobody gave.
    void requireSurfaces() const;

    // Brings the forces to the place of the emitter at a moment of its clock, before the particles of a step move.
    void prepare(const Forces& forces, double clock);

    // Moves the particles from `begin` up to `end`. It touches those particles alone, so parts of the store move on several threads at once.
    void move(float deltaSeconds, std::size_t begin, std::size_t end) noexcept;

    [[nodiscard]] bool castsRays() const noexcept;

    // Keeps where the particles are before a step, and where each new particle was born, which the rays of the step start from.
    void noteStarts();
    void clearStarts() noexcept;
    void noteStart(math::Vec3 position);

    // Casts the ways of the particles from `begin` on through the physics world, from the starts, which line up with them.
    void collideWithWorld(std::size_t begin);

  private:
    // An attractor in the space of the particles, with its distances scaled.
    struct Pull {
        math::Vec3 position{};
        float strength = 0.0F;
        float reach = 0.0F;
        float killReach = 0.0F;
    };

    // Hits slower than this, in meters per second, only stop a particle that bounces against the surface, so particles that rest on a floor neither bounce nor report hits, while particles that stick or die do so at any speed.
    static constexpr float kRestingSpeed = 0.5F;

    // How far from the surface a particle rests that a ray stopped, in meters, so the next ray starts outside of it.
    static constexpr float kSkin = 0.001F;

    // The particles that no ray follows in a step, since they did not travel the way from their start.
    static constexpr std::uint8_t kNoRay = ParticleStore3D::kStuck | ParticleStore3D::kWrapped;

    [[nodiscard]] math::Vec3 getAcceleration(std::size_t index) const noexcept;

    // The vector of the vector field at the place of a particle, in the space of the particles, or nothing outside of its area.
    [[nodiscard]] std::optional<math::Vec3> getPush(math::Vec3 point) const noexcept;

    // Adds the pull of every attractor, and returns whether one of them removes the particle.
    [[nodiscard]] bool addPulls(math::Vec3 point, math::Vec3& acceleration) const noexcept;
    void collideWithFloor(std::size_t index) noexcept;
    void collideWithArea(std::size_t index) noexcept;
    void collideWithHeights(std::size_t index) noexcept;
    void collideWithField(std::size_t index) noexcept;
    void keepInBounds(std::size_t index) noexcept;

    // Places a particle against the surface it hit, with both in the space of the particles, and bounces, sticks or ends it.
    void collide(std::size_t index, math::Vec3 contact, math::Vec3 normal) noexcept;

    // The distance from the center of a particle at which it touches what it collides with.
    [[nodiscard]] float getReach(std::size_t index) const noexcept;
    void expire(std::size_t index) noexcept;

    // Moves a particle to the position with the velocity, or ends it where it was and returns `false` when either is past the range of floats.
    bool settle(std::size_t index, math::Vec3 position, math::Vec3 velocity) noexcept;

    const EmitterConfig3D& config;
    const EmitterPlace3D& place;
    ParticleStore3D& store;
    const math::Noise3D& noise;
    Forces current;
    math::Vec3 axis = math::Vec3::up();
    float flow = 0.0F;
    std::vector<Pull> pulls;
    std::vector<math::Vec3> starts;
    physics3d::RayBatch3D rays;
    std::shared_ptr<physics3d::PhysicsWorld3D> collisionWorld;
    std::uint32_t collisionMask = ~std::uint32_t{0};
    std::shared_ptr<const HeightField3D> collisionHeights;
    PlacedDistanceField3D collisionField;
    PlacedVectorField3D vectorField;
};

} // namespace haylen::particles3d
