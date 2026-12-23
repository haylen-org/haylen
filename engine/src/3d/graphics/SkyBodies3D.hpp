#pragma once

#include <cstdint>
#include <limits>

#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The sun and the moon of a render world, which its directional lights show as in the sky: the light that names itself the sun, or else the brightest one that leaves the choice to the engine, and the brightest one that names itself the moon.
struct SkyBodies3D {
    static constexpr std::uint32_t kNone = std::numeric_limits<std::uint32_t>::max();

    // A body of the sky: the direction toward it, the angle from the middle of its disk to its edge in radians, its light in linear red, green and blue as the app gave it, before any air dims it, the share of that light that its phase leaves, and the place of its light among the lights of the world, or `kNone` for a world without that body.
    struct Body {
        math::Vec3 toward = math::Vec3::up();
        float edge = 0.0F;
        math::Vec3 light{};
        float phase = 1.0F;
        std::uint32_t place = kNone;

        [[nodiscard]] bool shines() const noexcept {
            return place != kNone;
        }

        // The light that the body sends to the world in its phase.
        [[nodiscard]] math::Vec3 getShine() const noexcept {
            return light * phase;
        }
    };

    Body sun{};
    Body moon{};

    // Picks by the light that the app gave each light, so a sun that the air dims stays the sun. Lights of the same strength go by the slot of their handle, which no removal of another light changes.
    [[nodiscard]] static SkyBodies3D find(const RenderWorld3D& world);

    // Turns the directions toward the bodies.
    void turn(const math::Quat& rotation) noexcept;

    // Gives the moon the phase that the sun of the world lights it in. A world without a sun keeps a full moon.
    void lightMoon() noexcept;

    // The share of the light of a full moon that a moon gives at a phase angle in radians, the angle between the sun and the eye as the moon sees them, from 0 for a full moon to pi for a new one. The ground of the moon scatters light as dust does, so the lit part of its disk is about as bright at the edge as in the middle.
    [[nodiscard]] static float getPhaseShare(double angle) noexcept;

    // Whether the sky of these bodies looks the same as that of the others: the same light from directions that lie closer together than a sky shows.
    [[nodiscard]] bool isNear(const SkyBodies3D& other) const noexcept;

    // Whether a body came, left, moved farther than `kJumpAngle` or took another hue since the bodies of a moment before, as at a cut, while a sun that only runs fast moves less in a frame.
    [[nodiscard]] bool hasJumpedFrom(const SkyBodies3D& before) const noexcept;

    // The angle of a jump in radians, three degrees, and the share by which a channel of a hue, the numbers of an air or a height change in one.
    static constexpr float kJumpAngle = 0.05235988F;
    static constexpr float kJumpShare = 0.1F;

  private:
    // The distance between two directions under which a sky stays as it is, about a hundredth of a degree.
    static constexpr float kNearDirections = 2e-4F;

    // The change of a phase that goes with that distance.
    static constexpr float kNearPhases = 5e-4F;

    // The phase angle under which a moon counts as full, and as new this close to pi.
    static constexpr double kPhaseEnd = 1e-3;

    [[nodiscard]] static bool isNear(const Body& first, const Body& second) noexcept;
    [[nodiscard]] static bool hasJumped(const Body& before, const Body& now) noexcept;
    [[nodiscard]] static math::Vec3 getHue(const Body& body) noexcept;
};

} // namespace haylen::graphics3d
