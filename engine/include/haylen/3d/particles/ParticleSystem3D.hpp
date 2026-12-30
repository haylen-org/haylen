#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/particles/ParticleEffect3D.hpp"
#include "haylen/3d/particles/ParticleEmitter3D.hpp"
#include "haylen/3d/particles/PlacedDistanceField3D.hpp"
#include "haylen/3d/particles/PlacedVectorField3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::physics3d {
class PhysicsWorld3D;
}

namespace haylen::particles3d {

class HeightField3D;
class ParticleKit3D;

// The emitters of an effect, which update, draw, move, scale, turn and restart together, such as the flash, fireball, smoke and debris of an explosion. Every emitter sits at its offset from the position of the system, and the system draws all of them as one part of a render world.
class ParticleSystem3D final : public graphics3d::RenderWorld3D::Part {
  public:
    // Throws what `ParticleEmitter3D` throws for the configuration of each emitter.
    explicit ParticleSystem3D(const ParticleEffect3D& effect, std::uint64_t seed = 0, const std::shared_ptr<ParticleKit3D>& kit = {});

    void update(float deltaSeconds);
    void update(float deltaSeconds, core::JobSystem& jobs);
    void restart();
    void clear() noexcept;

    [[nodiscard]] std::size_t getCount() const noexcept;
    [[nodiscard]] bool isAlive() const noexcept;
    [[nodiscard]] bool isEmitting() const noexcept;
    void setEmitting(bool value) noexcept;

    // Gives every emitter what its particles collide with and what pushes them, as `ParticleEmitter3D` takes it.
    void setCollisionWorld(const std::shared_ptr<physics3d::PhysicsWorld3D>& world, std::uint32_t mask = ~std::uint32_t{0});
    void setCollisionHeights(const std::shared_ptr<const HeightField3D>& heights);
    void setCollisionField(const PlacedDistanceField3D& field);
    void setVectorField(const PlacedVectorField3D& field);

    // The place of the system, whose setters throw as those of `ParticleEmitter3D` do.
    [[nodiscard]] math::Vec3 getPosition() const noexcept {
        return position;
    }
    void setPosition(math::Vec3 value);
    [[nodiscard]] math::Quat getRotation() const noexcept {
        return rotation;
    }
    void setRotation(const math::Quat& value);
    [[nodiscard]] float getScale() const noexcept {
        return scale;
    }
    void setScale(float value);

    [[nodiscard]] std::size_t getEmitterCount() const noexcept {
        return emitters.size();
    }
    [[nodiscard]] const std::shared_ptr<ParticleEmitter3D>& getEmitter(std::size_t index) const;
    [[nodiscard]] const std::string& getName(std::size_t index) const;

    // Returns the emitter with the name, or nothing when no emitter has it.
    [[nodiscard]] std::shared_ptr<ParticleEmitter3D> findEmitter(std::string_view name) const;

    void prepare(graphics3d::RenderWorld3D& world) override;
    void see(const graphics3d::RenderWorld3D::View& seen) override;
    [[nodiscard]] bool owns(graphics3d::MeshInstance3D instance) const noexcept override;

    // Moves the particles with the place they stand at, which the render world that holds them calls as its origin moves.
    void shiftOrigin(const math::DVec3& offset) override;
    void leave(graphics3d::RenderWorld3D& world) noexcept override;

  private:
    // A component whose node comes on again starts from where the node stands.
    friend class ParticlesComponent3D;

    struct Placed {
        std::string name{};
        math::Vec3 offset{};
        float scale = 1.0F;
        std::shared_ptr<ParticleEmitter3D> emitter;
    };

    // Places every emitter at its offset, turned and scaled with the system.
    void place();

    // Places the emitters without spawning anything along the way they went while the system rested.
    void hold();

    // Goes on after a rest that nobody saw from where it stands, with the particles that it had around it.
    void carry();

    // Whether what still plays goes on until the app stops it, the seconds in which the particles take their whole room, whether particles born after a turn take the same room, the count of the changes that code asked for and the box in the world that holds what shows.
    [[nodiscard]] bool isEndless() const noexcept;
    [[nodiscard]] float getSettleSeconds() const noexcept;
    [[nodiscard]] bool isSameTurned() const noexcept;
    [[nodiscard]] std::uint64_t getChanges() const noexcept;
    [[nodiscard]] std::optional<math::Box3D> getShownBox() const;
    void step(float deltaSeconds, core::JobSystem* jobs);
    [[nodiscard]] const Placed& at(std::size_t index) const;

    math::Vec3 position{};
    math::Quat rotation = math::Quat::identity();
    float scale = 1.0F;
    std::vector<Placed> emitters;
};

} // namespace haylen::particles3d
