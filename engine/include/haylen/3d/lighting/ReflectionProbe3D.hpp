#pragma once

#include <array>
#include <cstdint>
#include <optional>

#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::lighting3d {

// A reflection probe of a 3D world: what the surfaces inside a box mirror of the place around them, such as the walls of a room, in front of the environment of the world. The renderer captures the world around the probe into the six faces of a cube, blurs it for each roughness and keeps it with the captures of the other probes. The surfaces inside its box, those on its faces included, take its light instead of that of the sky, and those outside it by a share that shrinks to nothing over its `blendDistance`.
struct ReflectionProbe3D {
    // When the renderer captures the world again: only once, over every interval of seconds, whenever the probe moved, or whenever the sky or a light that shows the sun or the moon of its world changed. A probe captures again in every mode once a refresh asks for it, once the world gives it other options of what its capture draws, and after a lost GPU device.
    enum class Update : std::uint8_t {
        Once,
        Interval,
        Move,
        Sky,
    };

    // The sides in pixels of the faces of a capture.
    static constexpr int kMinResolution = 16;
    static constexpr int kMaxResolution = 512;

    // The most faces of a capture that a frame draws, which are all the faces of a cube.
    static constexpr int kMaxFacesPerFrame = 6;

    // The middle of the box in the world, its rotation, and its size in meters along its own axes.
    math::Vec3 position{};
    math::Quat rotation = math::Quat::identity();
    math::Vec3 size{10.0F, 10.0F, 10.0F};

    // Where the capture stands from the middle of the box, along the axes of the box, such as a place clear of a column that fills the middle of a hall.
    math::Vec3 captureOffset{};

    // The distance in meters outside the faces of the box over which the share of the probe shrinks to nothing, so the light of a room fades into that of the next one past its door. At 0 the probe ends at its faces.
    float blendDistance = 0.5F;

    // Whether the reflections meet the walls of the box, so what a surface mirrors stays where the walls stand as the camera moves, as a room asks for. Without it the light of the probe lies infinitely far away, as that of a sky, which suits an open place.
    bool boxProjection = true;

    // The scale of the light of the probe.
    float intensity = 1.0F;

    // Where the light of two probes meets, the probe of the higher priority gives its share first and leaves the rest to the others, and among probes of one priority the one with the smaller box.
    int priority = 0;

    // The side in pixels of the faces of the capture, a power of 2 from 16 to 512.
    int resolution = 128;

    Update update = Update::Sky;

    // The seconds from the start of a capture to the next one for a probe that updates by an interval, where 0 starts the next one as soon as the last one shows.
    float updateInterval = 0.0F;

    // The faces of a capture that the renderer draws in one frame, from 1 to `kMaxFacesPerFrame`, so the cost of a capture spreads over frames, or none for the faces that the quality of the renderer gives. Until the app shows its first complete frame, a frame draws all six.
    std::optional<int> facesPerFrame{};

    // The instances that take the light of the probe, those whose layers share a bit with its own, and the instances that its captures draw.
    std::uint32_t layers = 0xFFFFFFFFU;
    std::uint32_t captureLayers = 0xFFFFFFFFU;

    // The distances in meters from the capture between which it draws the world, and the color in sRGB behind its surfaces in a world without an environment.
    float nearPlane = 0.1F;
    float farPlane = 100.0F;
    math::Color clearColor = math::Color::black();

    // The sky that the probe shows instead of a capture of the world, such as a cube that an artist made or that a tool baked. Its reflection intensity and its rotation apply, and the probe captures nothing.
    std::optional<Environment3D> environment{};

    // Whether that sky turns with the box, as what a tool baked along the axes of a room does when the room turns, while the sky of the world outside stays where it is.
    bool turnsEnvironment = false;

    bool visible = true;

    friend bool operator==(const ReflectionProbe3D&, const ReflectionProbe3D&) = default;

    // Returns the probe with its rotation at a length of 1. Throws `std::invalid_argument` with a sentence for a position, a capture offset or a clear color that is not finite, a rotation of length 0, a size that is not finite and above 0 along each axis, a blend distance, an intensity or an update interval that is not a finite number of 0 or more, a resolution that is no power of 2 from 16 to 512, faces of a frame outside 1 to 6, and planes that do not run from a distance above 0 to a farther one.
    [[nodiscard]] static ReflectionProbe3D check(const ReflectionProbe3D& value);

    // Where the capture of the probe stands in the world.
    [[nodiscard]] math::Vec3 getCapturePosition() const noexcept {
        return position + rotation.rotate(captureOffset);
    }

    // The distance in meters from the middle of the box past which the probe gives no light.
    [[nodiscard]] float getReach() const noexcept {
        return size.getLength() * 0.5F + blendDistance;
    }
};

} // namespace haylen::lighting3d

namespace haylen::core {

template <> struct EnumNames<haylen::lighting3d::ReflectionProbe3D::Update> : EnumTable<haylen::lighting3d::ReflectionProbe3D::Update> {
    static constexpr std::array<Entry, 4> kNames{{{"once", Value::Once}, {"interval", Value::Interval}, {"move", Value::Move}, {"sky", Value::Sky}}};
};

} // namespace haylen::core
