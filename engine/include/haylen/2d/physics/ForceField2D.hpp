#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionFilter2D.hpp"
#include "haylen/2d/physics/Simulation2D.hpp"
#include "haylen/2d/physics/WorldHelper2D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

class PhysicsWorld2D;

// An area of a world that pushes the dynamic bodies inside it every step, in C++ without a call per body: radial fields pull toward their center, like magnets, attractors and the gravity of planets, or push away with a negative strength, directional fields push one way like wind and conveyors of air, vortex fields swirl, buoyancy fields are water that floats bodies by the area they have under the surface and drags them toward its flow, and wind fields are air that pushes each shape by the size it shows the wind and by how fast the air passes it. Applying a field never wakes a body, so floating and resting bodies fall asleep, and changing the field wakes the bodies in it, while moving it also wakes those that it leaves. The field acts every step of its world until it is removed, so it must go before its world.
class ForceField2D final : public WorldHelper2D {
  public:
    enum class Kind : std::uint8_t {
        Radial,
        Directional,
        Vortex,
        Buoyancy,
        Wind,
    };

    // How the strength fades with the distance from the center: not at all, linearly to zero at the radius, or with the inverse square of the distance beyond `minDistance`, like gravity.
    enum class Falloff : std::uint8_t {
        None,
        Linear,
        InverseSquare,
    };

    // A rectangle that the field never reaches, such as the hold of a boat below the water line or a shelter from the wind, so it leaves alone the bodies whose center of mass lies inside. A rectangle with a body moves with that body, in its space, and never shields that body itself.
    struct Exclusion {
        std::optional<Body2D> body{};
        math::Vec2 position{};
        float rotation = 0.0F;
        math::Vec2 size{};
    };

    // The area is a circle of `radius` around the position when the radius is positive, a rectangle of `size` centered on it when the size is not zero, and otherwise the polygon of `points` around it. The strength is an acceleration in world units per second squared, the same for every body, or a force when `acceleration` is false, which pushes light bodies further. Radial fields pull toward the center and vortex fields turn clockwise on screen with a positive strength. Drag slows bodies toward the flow by that share of their speed every second. Buoyancy fields float bodies with the density of their water in kilograms per square meter and need a convex area whose top is the surface. The strength of a wind field is the speed of its air in world units per second along the direction. Its air resists the motion of a body by the share `airDrag` of the speed of the body, so a body that moves with the wind feels none at 1, and turns the share `lift` of its push across the wind, which makes plates and leaves sail.
    struct Options {
        Kind kind = Kind::Radial;
        math::Vec2 position{};
        float radius = 0.0F;
        math::Vec2 size{};
        std::vector<math::Vec2> points{};
        float strength = 0.0F;
        math::Vec2 direction{1.0F, 0.0F};
        Falloff falloff = Falloff::None;
        float minDistance = 0.0F;
        bool acceleration = true;
        float density = 1.0F;
        float linearDrag = 0.0F;
        float angularDrag = 0.0F;
        float airDrag = 1.0F;
        float lift = 0.0F;
        math::Vec2 flow{};
        std::vector<Exclusion> exclusions{};
        CollisionFilter2D filter{};
        bool enabled = true;
    };

    // Throws `std::invalid_argument` for an area without size, a polygon with fewer than three points, a buoyancy area that is not convex, a zero direction, negative drags, density or minimum distance, a number that is not finite, an inverse square falloff without a minimum distance, or an exclusion without a size or with a body that is not a live body of the world.
    ForceField2D(PhysicsWorld2D& owner, const Options& settings);
    ~ForceField2D();

    ForceField2D(const ForceField2D&) = delete;
    ForceField2D& operator=(const ForceField2D&) = delete;

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }
    [[nodiscard]] PhysicsWorld2D& getWorld() const noexcept {
        return world;
    }

    // Changes every option, checked as the constructor checks them, and wakes the bodies inside the field before and after the change. An exclusion that the field already held leaves once its body was removed.
    void setOptions(const Options& value);
    void setEnabled(bool value);
    void setStrength(float value);
    void setPosition(math::Vec2 value);
    void setDirection(math::Vec2 value);
    void setFlow(math::Vec2 value);
    void setDensity(float value);
    void setLinearDrag(float value);
    void setAngularDrag(float value);
    void setAirDrag(float value);
    void setLift(float value);

    // Takes a whole list in place of the one it has and wakes the bodies in the field. An exclusion that the field already held leaves once its body was removed. Throws as the constructor does.
    void setExclusions(std::vector<Exclusion> value);

    // Stops the field for good, which also happens when it is removed.
    void remove();
    [[nodiscard]] bool isValid() const noexcept {
        return !destroyed;
    }

    // Returns the bounds of the area and the number of bodies the field pushed in the last step.
    [[nodiscard]] math::Rect2D getBounds() const;
    [[nodiscard]] std::size_t getBodyCount() const noexcept {
        return bodyCount;
    }

    void saveState(std::vector<std::byte>& bytes) const override;
    [[nodiscard]] bool restoreState(std::span<const std::byte>& bytes) override;
    void hashLayout(core::Fnv1a<std::uint64_t>& hash) const override;
    void hashState(core::Fnv1a<std::uint64_t>& hash) const override;

  private:
    static constexpr std::string_view kStateKind = "forceField2d";
    static constexpr const char* kFiniteMessage = "The values of a force field must be finite numbers.";
    static constexpr const char* kDragMessage = "A force field needs drags of zero or more.";

    // Circles and capsules become polygons with this many points on each half turn when they are clipped against water.
    static constexpr int kRoundSteps = 8;

    // The outline of the area of the options around their position, which is empty for a circle.
    [[nodiscard]] static std::vector<math::Vec2> outlineArea(const Options& value);
    void check(const Options& value, const std::vector<math::Vec2>& outlined) const;
    void dropGone(std::vector<Exclusion>& exclusions) const;
    void checkExclusions(const std::vector<Exclusion>& exclusions) const;

    // Sets a setting and wakes the bodies in the field when the value is another one.
    template <typename Value> void change(Value& setting, const Value& value);
    [[nodiscard]] bool contains(math::Vec2 point) const;
    [[nodiscard]] bool isExcluded(const Body2D& body) const;
    [[nodiscard]] float fade(float distance) const noexcept;
    // Lists the dynamic shapes whose bounds overlap the area.
    void gather();
    void wake();
    void update(float deltaSeconds);
    void push(Body2D body);
    void floatShape(Body2D body, const Simulation2D::Part& part, float deltaSeconds);

    // The share of its drag that the water gives the body whose parts start at the index, all of it unless a step of it would push a light body past the speed of the water.
    [[nodiscard]] float limitDrag(const Body2D& body, std::size_t first, float deltaSeconds);
    void blowShape(const Simulation2D::Part& part);

    // Fills `outline` with the points of the part, none for a part without an area, and `submerged` with what the convex area of the field holds of that outline.
    void readOutline(const Simulation2D::Part& part);
    void clipOutline();

    PhysicsWorld2D& world;
    Options options;
    std::vector<math::Vec2> area;
    // The dynamic parts in the bounds of the area, in the world, sorted by their bodies.
    std::vector<Simulation2D::Part> targets;

    // The outline of a part, what lies under water of it and the polygon that the clipping works on, which keep their memory from one step to the next.
    std::vector<math::Vec2> outline;
    std::vector<math::Vec2> submerged;
    std::vector<math::Vec2> clipped;
    float dragShare = 1.0F;
    std::size_t bodyCount = 0;
    core::Connection hook;
    bool destroyed = false;
};

} // namespace haylen::physics2d

namespace haylen::core {

template <> struct EnumNames<haylen::physics2d::ForceField2D::Kind> : EnumTable<haylen::physics2d::ForceField2D::Kind> {
    static constexpr std::array<Entry, 5> kNames{{{"radial", Value::Radial}, {"directional", Value::Directional}, {"vortex", Value::Vortex}, {"buoyancy", Value::Buoyancy}, {"wind", Value::Wind}}};
};

template <> struct EnumNames<haylen::physics2d::ForceField2D::Falloff> : EnumTable<haylen::physics2d::ForceField2D::Falloff> {
    static constexpr std::array<Entry, 3> kNames{{{"none", Value::None}, {"linear", Value::Linear}, {"inverseSquare", Value::InverseSquare}}};
};

} // namespace haylen::core
