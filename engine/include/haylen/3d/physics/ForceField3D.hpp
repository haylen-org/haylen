#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/SoftBody3D.hpp"
#include "haylen/3d/physics/WorldHelper3D.hpp"
#include "haylen/3d/physics/WorldState3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/GerstnerWaves3D.hpp"
#include "haylen/math/Obb3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

class PhysicsWorld3D;

// An area of a 3D world that acts on the awake dynamic bodies inside it before every step, in C++ without a call for each body: radial fields pull toward their center, like a magnet or the gravity of a small planet, or push away with a negative strength, directional fields push one way, like an area of other gravity or a jet of air, vortex fields swirl around their axis, wind fields drag bodies toward the velocity of their air and push the faces of soft bodies by the area they show it, and buoyancy fields are water that floats bodies by the volume they have under its surface. A field never wakes a body, so bodies that rest in it fall asleep, and changing the field wakes the bodies inside it. The field acts every step of its world until it is destroyed, so it must go before its world.
class ForceField3D final : public WorldHelper3D {
  public:
    enum class Kind : std::uint8_t {
        Radial,
        Directional,
        Vortex,
        Wind,
        Buoyancy,
    };

    // How the strength fades with the distance from the center: not at all, linearly to zero at the radius, or with the inverse square of the distance beyond `minDistance`, like gravity.
    enum class Falloff : std::uint8_t {
        None,
        Linear,
        InverseSquare,
    };

    // A box where water never reaches, such as the hold of a boat below the water line, so the bodies whose center of mass lies inside float on nothing. A box with a body moves with that body, in its space, and never takes the water away from that body itself.
    struct Exclusion {
        std::optional<Body3D> body{};
        math::Vec3 position{};
        math::Quat rotation = math::Quat::identity();
        math::Vec3 size{1.0F, 1.0F, 1.0F};
    };

    // The water at a point: where its surface lies above or below the point, the normal of the surface and the velocity of the water there, in the world.
    struct Surface {
        math::Vec3 point{};
        math::Vec3 normal{0.0F, 1.0F, 0.0F};
        math::Vec3 velocity{};
    };

    // The area is a sphere of `radius` around the position when the radius is positive, and otherwise a box of `size` turned by the rotation. The strength is an acceleration in meters per second squared, the same for every body, or a force in newtons when `acceleration` is false, which pushes light bodies further. A body is inside when its center of mass is, except in water, which floats every body whose bounds reach it. Radial fields pull toward the center with a positive strength, directional fields push along `direction`, and vortex fields turn counterclockwise around `direction` as seen from where it points. Wind is air that moves along `direction` at the speed of `strength` and drags each body toward its velocity by the share `airDrag` of the difference each second, as an acceleration, or as a force for each kilogram per second when `acceleration` is false, and drags each soft body whose bounds have their center inside as `SoftBody3D::applyWind` does. The other kinds act on rigid bodies alone. A field that replaces gravity cancels the gravity of the world for the bodies inside it, as an area of other gravity does. Drags slow the bodies inside by that share of their speed each second. Water floats bodies with its `density` in kilograms per cubic meter, has its surface on the top face of its box as the rotation turns it, which its `waves` move in the space of the box, slows the bodies in it by its drags, which suit about 0.5 and 0.01, and flows at `flow`, to which a flow map adds the current of each place, such as a river that runs faster in its middle: a grid of velocities along `x` and `z` of the box, `flowMapColumns` of them in each row over its width and its rows over its depth, sampled between the four nearest. The water floats every body on the plane that fits its surface over the footprint of the bounds of the body, through the point over its center of mass, so a hull that spans waves shorter than itself rides their average, and never floats a body whose center lies in one of its `exclusions`.
    struct Options {
        Kind kind = Kind::Radial;
        math::Vec3 position{};
        math::Quat rotation = math::Quat::identity();
        float radius = 0.0F;
        math::Vec3 size{};
        float strength = 0.0F;
        math::Vec3 direction{0.0F, -1.0F, 0.0F};
        Falloff falloff = Falloff::None;
        float minDistance = 0.0F;
        bool acceleration = true;
        bool replaceGravity = false;
        float linearDrag = 0.0F;
        float angularDrag = 0.0F;
        float airDrag = 1.0F;
        float density = 1000.0F;
        math::Vec3 flow{};
        math::GerstnerWaves3D waves{};
        std::vector<math::Vec2> flowMap{};
        int flowMapColumns = 0;
        std::vector<Exclusion> exclusions{};
        std::uint32_t mask = ~std::uint32_t{0};
        bool enabled = true;
    };

    // Throws `std::invalid_argument` with a sentence that names the option for an area without size, a direction of zero, values that are not finite, negative drags, density or minimum distance, a rotation that is not of length one, an inverse square falloff without a minimum distance, water that is not a box, a flow map whose velocities do not fill its rows or are not finite and an exclusion without a size, with a rotation that is not of length one or with a body that is not a live body of the world.
    ForceField3D(PhysicsWorld3D& owner, const Options& settings);
    ~ForceField3D() override;

    ForceField3D(const ForceField3D&) = delete;
    ForceField3D& operator=(const ForceField3D&) = delete;

    // Stops the field at once, before the object goes. Destroying a destroyed field does nothing.
    void destroy() noexcept;
    [[nodiscard]] bool isValid() const noexcept {
        return !destroyed;
    }

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // Changes the options, checked as the constructor checks them, and wakes the bodies inside the field before and after the change. An exclusion that the field already held leaves once its body was destroyed.
    void setOptions(const Options& value);

    // The box that holds the area of the field in the world.
    [[nodiscard]] math::Box3D getBounds() const;

    // Whether the point lies in the area of the field, which for water is under its surface.
    [[nodiscard]] bool contains(math::Vec3 point) const;

    // The surface of the water above or below the point, with its waves at the time of the field and the velocity of its flow, flow map and waves there. Allocates nothing.
    [[nodiscard]] Surface getSurface(math::Vec3 point) const;

    // Writes the box of each exclusion where it lies now in the world into the list, which it clears first, such as for a water surface that keeps the water it draws out of a dry hold. A box of a body moves with that body, and an exclusion whose body was destroyed writes no box. Allocates only while the list grows.
    void readExclusionBoxes(std::vector<math::Obb3D>& boxes) const;

    // The time of the waves in seconds, which every step of the world advances while the field is enabled, so a renderer that draws the same waves reads it. Throws `std::invalid_argument` for a time that is not finite.
    [[nodiscard]] double getTime() const noexcept {
        return time;
    }
    void setTime(double value);

    [[nodiscard]] const PhysicsWorld3D& getWorld() const noexcept {
        return world;
    }

    // The rigid and soft bodies that the last step acted on.
    [[nodiscard]] std::size_t getBodyCount() const noexcept {
        return bodyCount;
    }

    // The state of the helper, as `WorldHelper3D` describes.
    void saveState(WorldState3D::Writer& state) const override;
    [[nodiscard]] bool restoreState(WorldState3D::Reader& state) override;
    void hashLayout(core::Fnv1a<std::uint64_t>& hash) const override;
    void hashState(core::Fnv1a<std::uint64_t>& hash) const override;

  private:
    friend class Boat3D;

    // The name of the helper in the layout of a world.
    static constexpr std::string_view kStateKind = "forceField3d";

    // One copy of the options with their hash, so the states of the steps between two changes hold the waves and the flow map once, and a hash of the world reads them once.
    struct Shared {
        Options options{};
        std::uint64_t hash = 0;
    };

    [[nodiscard]] const std::shared_ptr<const Shared>& share() const;
    [[nodiscard]] static std::uint64_t computeHash(const Options& value);
    void check(const Options& value) const;
    // The current at a point of the water, its flow with the flow map there and without the motion of its waves.
    [[nodiscard]] math::Vec3 getCurrent(math::Vec3 point) const;
    [[nodiscard]] math::Vec3 sampleFlowMap(math::Vec3 local) const;
    [[nodiscard]] static math::Obb3D placeExclusion(const Exclusion& exclusion);
    [[nodiscard]] bool isGone(const Exclusion& exclusion) const;
    [[nodiscard]] bool isExcluded(const Body3D& body, math::Vec3 center) const;
    [[nodiscard]] Surface getSurfaceUnder(const Body3D& body, math::Vec3 center) const;
    [[nodiscard]] float fade(float distance) const;
    [[nodiscard]] math::Vec3 getPush(const Body3D& body, math::Vec3 center) const;
    void update(float deltaSeconds);
    void actOn(Body3D& body, float deltaSeconds);
    void blow(float deltaSeconds);
    void wake();
    void shift(math::Vec3 offset);

    PhysicsWorld3D& world;
    Options options;

    // The options as the saves and the hashes since their last change share them, or nothing after a change.
    mutable std::shared_ptr<const Shared> shared;
    core::Connection hook;
    core::Connection originHook;
    bool destroyed = false;
    std::size_t bodyCount = 0;
    double time = 0.0;

    // The bodies and soft bodies near the area, which every step reuses.
    std::vector<Body3D> nearby;
    std::vector<SoftBody3D> nearbySoft;
};

} // namespace haylen::physics3d

namespace haylen::core {

template <> struct EnumNames<haylen::physics3d::ForceField3D::Kind> : EnumTable<haylen::physics3d::ForceField3D::Kind> {
    static constexpr std::array<Entry, 5> kNames{{{"radial", Value::Radial}, {"directional", Value::Directional}, {"vortex", Value::Vortex}, {"wind", Value::Wind}, {"buoyancy", Value::Buoyancy}}};
};

template <> struct EnumNames<haylen::physics3d::ForceField3D::Falloff> : EnumTable<haylen::physics3d::ForceField3D::Falloff> {
    static constexpr std::array<Entry, 3> kNames{{{"none", Value::None}, {"linear", Value::Linear}, {"inverseSquare", Value::InverseSquare}}};
};

} // namespace haylen::core
