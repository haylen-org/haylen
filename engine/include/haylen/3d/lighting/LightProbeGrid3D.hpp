#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "haylen/3d/lighting/LightProbes3D.hpp"
#include "haylen/3d/lighting/ReflectionProbe3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::lighting3d {

// A grid of light probes of a 3D world: the light that reaches the places of a box from every side, such as the light that the red wall of a room throws onto the floor and the people in it. Each probe holds the light around it, which the renderer captures from the world or which the app baked ahead, and a surface inside the box takes the light between the eight probes around it instead of the ambient light of the world and of its ambient and hemisphere lights. The share of the grid is whole inside the box and fades outside its faces.
struct LightProbeGrid3D {
    // When the renderer captures the world again, as for a reflection probe.
    using Update = ReflectionProbe3D::Update;

    // The sides in pixels of the faces of the captures.
    static constexpr int kMinResolution = 8;
    static constexpr int kMaxResolution = 64;

    // The most probes that the renderer captures in one frame, and the most times that a capture goes over the grid.
    static constexpr int kMaxProbesPerFrame = 8;
    static constexpr int kMaxBounces = 8;

    // The middle of the box in the world, its rotation, and its size in meters along its own axes. The outer probes lie on the faces of the box.
    math::Vec3 position{};
    math::Quat rotation = math::Quat::identity();
    math::Vec3 size{10.0F, 4.0F, 10.0F};

    // The probes along the x, y and z axis of the box, which baked probes replace by their own counts.
    std::array<int, 3> counts{6, 3, 6};

    // The distance in meters outside the faces of the box over which the share of the grid shrinks to nothing. At 0 the grid ends at its faces.
    float blendDistance = 1.0F;

    // How far from a surface along its normal it reads the light, in meters, so a wall takes the light of the room in front of it and less of that of the probes behind it.
    float normalBias = 0.2F;

    // The scale of the light of the grid.
    float intensity = 1.0F;

    // Where two grids meet, the grid of the higher priority gives its share first and leaves the rest to the others, and among grids of one priority the one with the smaller box.
    int priority = 0;

    // The side in pixels of the faces of the capture of a probe, a power of 2 from 8 to 64.
    int resolution = 32;

    Update update = Update::Once;

    // The seconds from the start of a capture of the grid to the next one for a grid that updates by an interval, where 0 starts the next one as soon as the last one ends.
    float updateInterval = 0.0F;

    // The probes that the renderer captures in one frame, from 1 to 8, each through six small views of the world. Until the app shows its first complete frame, a frame captures 8.
    int probesPerFrame = 1;

    // How often a capture goes over the grid. The first pass holds the light that the surfaces throw back from the lights, and each later one adds what they throw back from the light of the pass before it, so light comes around one more corner.
    int bounces = 2;

    // The instances that take the light of the grid, those whose layers share a bit with its own, and the instances that its captures draw, such as the walls and the furniture alone.
    std::uint32_t layers = 0xFFFFFFFFU;
    std::uint32_t captureLayers = 0xFFFFFFFFU;

    // The distances in meters from each probe between which its capture draws the world, and the color in sRGB behind its surfaces in a world without an environment.
    float nearPlane = 0.05F;
    float farPlane = 100.0F;
    math::Color clearColor = math::Color::black();

    // The light that a tool or the app baked, which the grid gives instead of captures of the world.
    std::optional<LightProbes3D> probes{};

    bool visible = true;

    friend bool operator==(const LightProbeGrid3D&, const LightProbeGrid3D&) = default;

    // Returns the grid with its rotation at a length of 1. Throws `std::invalid_argument` with a sentence for a value that is not finite or out of its range, and for counts that `LightProbes3D::checkCounts` refuses.
    [[nodiscard]] static LightProbeGrid3D check(const LightProbeGrid3D& value);

    [[nodiscard]] const std::array<int, 3>& getCounts() const noexcept {
        return probes ? probes->getCounts() : counts;
    }

    // Where a probe of a grid of the counts and the size stands from the middle of its box along its axes, by its place in the lists of `LightProbes3D`.
    [[nodiscard]] static math::Vec3 getProbeOffset(const std::array<int, 3>& counts, math::Vec3 size, std::size_t index) noexcept;

    // Where a probe stands in the world.
    [[nodiscard]] math::Vec3 getProbePosition(std::size_t index) const noexcept;

    // The distance in meters from the middle of the box past which the grid gives no light.
    [[nodiscard]] float getReach() const noexcept {
        return size.getLength() * 0.5F + blendDistance;
    }
};

} // namespace haylen::lighting3d
