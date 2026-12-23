#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "3d/graphics/ProbeRays3D.hpp"
#include "haylen/3d/lighting/LightProbeGrid3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics {
class Device;
} // namespace haylen::graphics

namespace haylen::graphics3d {

class RenderWorld3D;
class TraceScene3D;

// The light of one grid of light probes that follows its world. The rays go over the grid pass by pass, each of which adds one more corner that the light comes around. After a change the passes spread the light until it settles, then they average it, and then the grid rests, sends no ray and allocates nothing until something changes again.
class LiveProbes3D final {
  public:
    // The light of the environment behind the surfaces: its cube, whose rays read a blurred mip level, with its turn, how much of it lights diffusely and its revision.
    struct Sky {
        gpu::Device::Image cube{};
        std::array<float, 4> turn{0.0F, 0.0F, 0.0F, 1.0F};
        float light = 0.0F;
        float level = 0.0F;
        std::uint32_t revision = 0;

        friend bool operator==(const Sky&, const Sky&) = default;
    };

    // A world as the rays of its grids read it: its scene with a number that no other scene had, the place of its lights among the lists of the scene, its sky, and the light around the grids as the harmonics of its illuminance.
    struct World {
        const RenderWorld3D* address = nullptr;
        TraceScene3D* scene = nullptr;
        std::uint64_t number = 0;
        std::size_t lightList = 0;
        std::optional<Sky> sky{};
        std::array<std::array<float, 4>, 9> irradiance{};
    };

    // The probes whose light a frame changed, from the first one to the one after the last.
    struct Changed {
        int first = 0;
        int end = 0;

        [[nodiscard]] bool isEmpty() const noexcept {
            return first >= end;
        }
    };

    LiveProbes3D(graphics::Device& graphics, const std::array<int, 3>& gridCounts);

    // Takes the grid at its place in the world with the refreshes that the app asked for, and what its rays find there. A change starts the passes again from the light that the probes hold.
    void follow(const lighting3d::LightProbeGrid3D& grid, const math::DVec3& place, std::uint64_t refreshes, const World& world);

    // Plans runs of at most so many rays, one pass over the grid at most unless the frame repeats them, and returns the rays that they send.
    [[nodiscard]] int plan(ProbeRays3D& rays, int most, bool repeats);

    [[nodiscard]] const std::array<int, 3>& getCounts() const noexcept {
        return counts;
    }

    // Whether enough passes went over the grid for its light to show.
    [[nodiscard]] bool shows() const noexcept {
        return passes >= kShownPasses;
    }

    // Whether the light holds everything that the world throws back, so no ray leaves until something changes.
    [[nodiscard]] bool isResting() const noexcept {
        return spreading == 0 && averaged == kAveragePasses && cursor == 0;
    }

    [[nodiscard]] gpu::Device::Buffer getState() const noexcept {
        return state.getGpuBuffer();
    }

    // Marks the light of every probe as one that has yet to reach the pages.
    void touch() noexcept;

    [[nodiscard]] bool hasChanged() const noexcept {
        return !changed.isEmpty();
    }

    // Hands over the probes whose light changed since the last call.
    [[nodiscard]] Changed takeChanged() noexcept;

  private:
    // Everything that the light depends on besides the place of the grid and the passes.
    struct Subject {
        math::Quat rotation = math::Quat::identity();
        math::Vec3 size{};
        float normalBias = 0.0F;
        float blendDistance = 0.0F;
        float farPlane = 0.0F;
        std::uint32_t layers = 0;
        math::Color clearColor{};
        int raysPerProbe = 0;
        float hysteresis = 0.0F;
        std::uint64_t refreshes = 0;
        std::uint64_t sceneNumber = 0;
        std::uint64_t sceneRevision = 0;
        std::uint64_t lights = 0;
        std::optional<Sky> sky{};
        std::array<std::array<float, 4>, 9> irradiance{};

        friend bool operator==(const Subject&, const Subject&) = default;
    };

    // The passes before the light shows, those that spread a change at least and at most, and those that then average the light.
    static constexpr int kShownPasses = 12;
    static constexpr int kLeastSpreading = 64;
    static constexpr int kMostSpreading = 400;
    static constexpr int kAveragePasses = 48;

    // The share that a pass gives the light which feeds the next one, whose noise the light that shows averages out.
    static constexpr float kFastShare = 0.6F;

    [[nodiscard]] int getTotal() const noexcept {
        return counts[0] * counts[1] * counts[2];
    }

    void startPass() noexcept;
    void finishPass() noexcept;

    // The turn of the rays of a pass, from a sequence that covers the rotations evenly, so every pass looks between the rays of those before it and two runs of an app look the same way.
    [[nodiscard]] static std::array<float, 4> getTurn(std::uint32_t number) noexcept;

    graphics::Buffer state;
    std::array<int, 3> counts{};
    math::DVec3 origin{};
    std::optional<Subject> subject;
    ProbeRays3D::Settings settings;
    TraceScene3D* scene = nullptr;

    // The next probe of the pass that runs, the passes since the grid began, the passes that are left to spread the last change, those that averaged the light since, and the place of the next pass in the sequence of the turns.
    int cursor = 0;
    int passes = 0;
    int spreading = 0;
    int averaged = 0;
    std::uint32_t sequence = 0;
    Changed changed;
};

} // namespace haylen::graphics3d
