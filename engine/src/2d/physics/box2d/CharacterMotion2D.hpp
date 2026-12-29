#pragma once

#include <box2d/box2d.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "haylen/2d/physics/Character2D.hpp"
#include "haylen/2d/physics/CharacterMotion2D.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d::box2d {

class Simulation2D;

// The motion of a character through the mover queries of Box2D: the capsule gathers the planes it touches, the plane solver of Box2D slides it through them and a sweep stops it at what it hits, while a ray under its middle finds the ground and a sweep of its round bottom the edges beside it.
class CharacterMotion2D final : public physics2d::CharacterMotion2D {
  public:
    CharacterMotion2D(Simulation2D& owner, std::uint64_t body, const Character2D::Options& settings);

    [[nodiscard]] State move(math::Vec2 delta) override;
    [[nodiscard]] State setPosition(math::Vec2 value) override;
    [[nodiscard]] bool setShape(const std::shared_ptr<const CollisionShape2D>& shape, Fit fit) override;
    [[nodiscard]] math::Vec2 clip(math::Vec2 velocity) const override;
    void leaveGround() override;
    [[nodiscard]] Ground getGround() const override;
    void configure(float maxSlopeAngle, float floorDistance) override;
    void saveState(std::vector<std::byte>& bytes) const override;
    [[nodiscard]] bool restoreState(std::span<const std::byte>& bytes) override;
    void hashState(core::Fnv1a<std::uint64_t>& hash) const override;

  private:
    // A surface the capsule touches: its normal toward the character and how deep the character is in it, in meters.
    struct Plane {
        math::Vec2 normal{};
        float offset = 0.0F;
        std::uint64_t shape = 0;
    };

    // What a sweep of the capsule or the ground ray hit: how far along it went, the normal there, the point in meters and the shape.
    struct Probe {
        bool hit = false;
        float fraction = 1.0F;
        math::Vec2 normal{};
        math::Vec2 point{};
        std::uint64_t shape = 0;
    };

    struct Search {
        const CharacterMotion2D* motion = nullptr;
        math::Vec2 direction{};
        Probe probe{};
    };

    static constexpr std::size_t kPlaneCapacity = 16;
    static constexpr int kIterations = 5;

    // The surfaces that the capsule touches where it stands.
    struct Contacts {
        std::array<Plane, kPlaneCapacity> planes{};
        std::size_t count = 0;

        [[nodiscard]] std::span<Plane> view() noexcept {
            return std::span(planes).first(count);
        }
        [[nodiscard]] std::span<const Plane> view() const noexcept {
            return std::span(planes).first(count);
        }
    };

    struct Gathering {
        const CharacterMotion2D* motion = nullptr;
        Contacts contacts{};
    };

    // Moves shorter than this many meters end the sliding, and the character stands this many meters above the ground it finds.
    static constexpr float kTolerance = 0.01F;
    static constexpr float kSkin = 0.005F;

    // How far in meters a new shape may reach into what the character touches, since a character at rest stands on its ground.
    static constexpr float kFitMargin = 0.02F;

    // What a look for the room of a new shape found.
    struct Room {
        const CharacterMotion2D* motion = nullptr;
        bool blocked = false;
    };

    // The capsule that collides runs from the top of the character down to the step height above its feet.
    [[nodiscard]] b2Capsule makeCapsule(math::Vec2 center) const noexcept;

    // The character passes through sensors, its own body and the ground that carries it while it rides.
    [[nodiscard]] bool ignores(b2ShapeId shape) const noexcept;

    // A one-way platform holds the character only on its open side: a surface whose normal leans toward that side, which the character moves into or touches without being inside the platform. A character that drops through platforms passes them all.
    [[nodiscard]] bool passesOneWay(b2ShapeId shape, math::Vec2 normal, bool holding) const;

    // Whether the capsule overlaps nothing where the character stands. The character passes through one-way platforms that it is inside of, so they leave room.
    [[nodiscard]] bool fits(const CollisionShape2D::Capsule& next) const;
    static bool findBlock(b2ShapeId shape, void* context);
    static bool addPlane(b2ShapeId shape, const b2PlaneResult* result, void* context);
    static float addHit(b2ShapeId shape, b2Pos point, b2Vec2 normal, float fraction, void* context);
    [[nodiscard]] static b2Vec2 toVector(math::Vec2 value) noexcept;

    [[nodiscard]] bool isWalkable(math::Vec2 normal) const noexcept;

    // Gathers the surfaces the capsule touches. On the ground, surfaces too steep to stand on act as walls, so walking never climbs them.
    [[nodiscard]] Contacts gatherContacts(bool flattenSteep) const;

    // Slides through the planes toward the delta and returns how far it went.
    math::Vec2 slide(math::Vec2 delta, bool flattenSteep);
    [[nodiscard]] Probe cast(math::Vec2 from, math::Vec2 translation) const;

    // Casts the ground ray from inside the bottom of the capsule down to `reach` world units below the feet.
    [[nodiscard]] Probe castGround(float reach) const;

    // Sweeps the capsule down to `reach` world units below the feet for an edge that holds the round bottom of the feet beside the ray.
    [[nodiscard]] Probe castEdge(float reach) const;

    // Finds the ground under the character and stands on it when it lies within the step height above the feet or, when snapping, the floor distance below them.
    void stand(bool snap);

    // Finds the walls and the ceilings that the capsule touches where it stands now.
    void readSides();
    [[nodiscard]] math::Vec2 followGround() const;
    [[nodiscard]] math::Vec2 getGroundWay() const;

    // Goes ahead with the ground over the coming step, so both arrive together at its end.
    void ride();
    void push(const Contacts& met, math::Vec2 delta);
    void moveBody();
    [[nodiscard]] State getState() const noexcept;

    Simulation2D& simulation;
    std::uint64_t id;
    Character2D::Options options;

    // The shape of the character in world units, from which its feet lie one radius under the second end.
    CollisionShape2D::Capsule capsule;
    float scale;
    math::Vec2 position{};

    // What the character touched as the last move ended, before the ground carried it on.
    Contacts touched{};
    bool grounded = false;
    bool touching = false;
    bool onWall = false;
    bool onCeiling = false;
    math::Vec2 groundNormal{0.0F, -1.0F};
    std::uint64_t groundShape = 0;

    // The point under the feet in meters, in the world where the coming step takes it, and in the space of the ground body.
    math::Vec2 groundPoint{};
    math::Vec2 groundAnchor{};

    // The body that the character passes through while it rides it, or 0.
    std::uint64_t carrier = 0;
};

} // namespace haylen::physics2d::box2d
