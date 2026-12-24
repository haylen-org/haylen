#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "haylen/3d/lighting/LightHarmonics3D.hpp"
#include "haylen/3d/lighting/LightProbes3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::lighting3d {

// A grid of light probes of a 3D world: the light that reaches the places of a box from every side, such as the light that the red wall of a room throws onto the floor and the people in it. Each probe holds the light around it, which the renderer captures from the world or which the app baked ahead, and a surface inside the box takes the light between the eight probes around it instead of the ambient light of the world and of its ambient and hemisphere lights. The share of the grid is whole inside the box and fades outside its faces.
struct LightProbeGrid3D {
    // When the renderer gathers the light again: a capture once and again when the options change or `refresh` asks for it, by an interval, after the grid moved in the world, or, as `Live`, all the time by rays that each probe sends through the world, so the light follows every lamp, wall and door that changes. A device that traces no rays captures a live grid by its interval.
    enum class Update : std::uint8_t {
        Once,
        Interval,
        Move,
        Live,
    };

    // The sides in pixels of the faces of the captures.
    static constexpr int kMinResolution = 8;
    static constexpr int kMaxResolution = 64;

    // The most probes that the renderer captures in one frame, and the most times that a capture goes over the grid.
    static constexpr int kMaxProbesPerFrame = 8;
    static constexpr int kMaxBounces = 8;

    // The rays that a probe of a live grid sends each time that the rays go over the grid, and the largest share of its light that it keeps from the time before.
    static constexpr int kMinRaysPerProbe = 16;
    static constexpr int kMaxRaysPerProbe = 256;
    static constexpr float kMaxHysteresis = 0.99F;

    // The most levels of a live grid, and the share of a cell that such a grid moves before a level goes along by whole cells.
    static constexpr int kMaxLevels = 4;
    static constexpr float kLevelSlack = 0.75F;

    // The middle of the box in the world, its rotation, and its size in meters along its own axes. The outer probes lie on the faces of the box.
    math::Vec3 position{};
    math::Quat rotation = math::Quat::identity();
    math::Vec3 size{10.0F, 4.0F, 10.0F};

    // The probes along the x, y and z axis of the box, which baked probes replace by their own counts.
    std::array<int, 3> counts{6, 3, 6};

    // The boxes of a live grid around one middle, each with the counts of the grid and twice the size of the one before it, so the light is fine around the middle and reaches far. A grid of more than one level goes along with its position alone, keeps the axes of the world, and fades each level over its last cells instead of the blend distance. A view counts every level as a grid.
    int levels = 1;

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

    // The rays that each probe of a live grid sends each time that the rays go over the grid, whose count in a frame the quality of the renderer bounds, and the share of its light that a probe keeps from the time before, from 0 to 0.99, so a higher one holds stiller and follows a change later. A light that jumps, such as a lamp that goes out, takes a larger share of the new light by itself.
    int raysPerProbe = 64;
    float hysteresis = 0.9F;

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

    // The levels that hold light, which is one for a grid that captures the world or gives baked probes.
    [[nodiscard]] int getLevelCount() const noexcept {
        return update == Update::Live && !probes ? levels : 1;
    }

    // The size in meters of the box of a level, and of one of its cells.
    [[nodiscard]] math::Vec3 getLevelSize(int level) const noexcept;
    [[nodiscard]] math::Vec3 getLevelCell(int level) const noexcept;

    // The share of the light around a point of the world that the grid takes before the grids after it, 1 inside its box and less toward the end of its blend distance outside of it, over the levels that hold light.
    [[nodiscard]] float getShare(math::Vec3 point) const noexcept;

    // The baked light at a point of the world along the axes of the world, times the intensity of the grid, or nothing without baked probes and where the probes around the point count for nothing.
    [[nodiscard]] std::optional<LightHarmonics3D> sample(math::Vec3 point) const;

    // The distance in meters from the position past which a level of the grid gives no light.
    [[nodiscard]] float getReach(int level = 0) const noexcept;
};

} // namespace haylen::lighting3d

namespace haylen::core {

template <> struct EnumNames<haylen::lighting3d::LightProbeGrid3D::Update> : EnumTable<haylen::lighting3d::LightProbeGrid3D::Update> {
    static constexpr std::array<Entry, 4> kNames{{{"once", Value::Once}, {"interval", Value::Interval}, {"move", Value::Move}, {"live", Value::Live}}};
};

} // namespace haylen::core
