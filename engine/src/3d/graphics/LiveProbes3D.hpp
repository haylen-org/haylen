#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "3d/graphics/ProbeRays3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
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

class RadianceVolume3D;
class RadianceVolumes3D;
class RenderWorld3D;
class TraceScene3D;

// The light of one grid of light probes that follows its world, with the levels of the grid one after another in one state. The rays go over the grid pass by pass, each of which adds one more corner that the light comes around. Every probe keeps the light of its place when the grid moves. After a change the passes spread the light until it settles, then they average it, and then the grid rests, sends no ray and allocates nothing until something changes again.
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

    // A world as the rays of its grids read it: its scene with a number that no other scene had, the place of its lights among the lists of the scene, its sky, and the light around the grids as the harmonics of its illuminance, alone and with the ambient and hemisphere lights of the world.
    struct World {
        const RenderWorld3D* address = nullptr;
        TraceScene3D* scene = nullptr;
        std::uint64_t number = 0;
        std::size_t lightList = 0;
        std::optional<Sky> sky{};
        std::array<std::array<float, 4>, 9> irradiance{};
        std::array<std::array<float, 4>, 9> surroundings{};
    };

    // The probes of a level whose light a frame changed, from the first one to the one after the last.
    struct Changed {
        int first = 0;
        int end = 0;

        [[nodiscard]] bool isEmpty() const noexcept {
            return first >= end;
        }
    };

    LiveProbes3D(graphics::Device& graphics, const std::array<int, 3>& gridCounts, int levelCount);

    // Adds the lights of a world that light every point from every side to the harmonics of the illuminance around its grids.
    [[nodiscard]] static std::array<std::array<float, 4>, 9> addSurroundings(std::array<std::array<float, 4>, 9> irradiance, std::span<const lighting3d::Light3D> lights) noexcept;

    // Puts the grid with the middle of each of its levels at its place in the world.
    void place(const lighting3d::LightProbeGrid3D& grid, std::span<const math::DVec3> middles) noexcept;

    // Takes the options of the grid with the refreshes that the app asked for, and what its rays find at its place, where the levels past the first one send their rays through a volume of voxels that holds the whole level, for a grid that sees every layer. A change starts the passes again from the light that the grid holds at the places of its probes.
    void follow(const lighting3d::LightProbeGrid3D& grid, std::uint64_t refreshes, const World& world, const RadianceVolumes3D& volumes, const ProbeRays3D& rays);

    // Brings the light to the place of the grid. A level that moved keeps its light in the state and starts at another place of it, so only the probes that enter change, and a grid that turned or changed its size takes its light anew from the state before. The light of a single level follows once a probe stands `kLeastShift` of a cell from it, so a slow move never blurs it and a grid that trembles never loses any. Without room in the frame the light waits, and no ray leaves for a place that it has yet to reach.
    void moveLight(ProbeRays3D& rays);

    // Plans runs of at most so many rays, one pass over the grid at most unless the frame repeats them, and returns the rays that they send.
    [[nodiscard]] int plan(ProbeRays3D& rays, int most, bool repeats);

    [[nodiscard]] const std::array<int, 3>& getCounts() const noexcept {
        return counts;
    }

    [[nodiscard]] int getLevelCount() const noexcept {
        return static_cast<int>(levels.size());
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

    // The first probe of a level in the state, and the place from there where each of its axes starts, from which its probes go around.
    [[nodiscard]] int getFirst(int level) const noexcept {
        return level * getTotal();
    }
    [[nodiscard]] const std::array<int, 3>& getStart(int level) const noexcept {
        return levels[static_cast<std::size_t>(level)].start;
    }

    // Marks the light of every probe as one that has yet to reach the pages.
    void touch() noexcept;

    [[nodiscard]] bool hasChanged() const noexcept;

    // Hands over the probes of a level whose light changed since the last call.
    [[nodiscard]] Changed takeChanged(int level) noexcept;

  private:
    // The box of a level in the world.
    struct Box {
        math::DVec3 middle{};
        math::Quat rotation = math::Quat::identity();
        math::Vec3 size{};
    };

    // The rotation of a grid with the size of its first level.
    struct Stance {
        math::Quat rotation = math::Quat::identity();
        math::Vec3 size{};
    };

    // A level of the grid: where its middle is, where the light of the state stands with the place where it starts, what of it has yet to reach the pages, and the volume of voxels that its rays go through in the frame, or null for rays through the scene.
    struct Level {
        math::DVec3 place{};
        math::DVec3 middle{};
        std::array<int, 3> start{};
        Changed changed{};
        const RadianceVolume3D* volume = nullptr;
    };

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
        std::uint64_t volumes = 0;

        friend bool operator==(const Subject&, const Subject&) = default;
    };

    // The passes before the light shows, those that spread a change at least and at most, and those that then average the light.
    static constexpr int kShownPasses = 12;
    static constexpr int kLeastSpreading = 64;
    static constexpr int kMostSpreading = 400;
    static constexpr int kAveragePasses = 48;

    // The share that a pass gives the light which feeds the next one, whose noise the light that shows averages out.
    static constexpr float kFastShare = 0.6F;

    // The cells past the edge of a box of light that a probe may stand and still take the light of that edge.
    static constexpr float kEdgeCells = 2.0F;

    // The share of a cell that a grid moves along one of its axes before its light starts at another place.
    static constexpr float kLeastShift = 0.75F;

    // The angle in radians by which a grid turns before its light turns with it.
    static constexpr float kMostTurn = 0.1F;

    // The probes of a level.
    [[nodiscard]] int getTotal() const noexcept {
        return counts[0] * counts[1] * counts[2];
    }

    [[nodiscard]] graphics::Buffer createState() const;
    [[nodiscard]] math::Vec3 getCell(math::Vec3 size) const noexcept;

    // Finds the volume of each level, and returns a key that changes with what the volumes hold.
    [[nodiscard]] std::uint64_t findVolumes(const lighting3d::LightProbeGrid3D& grid, const RenderWorld3D& world, const RadianceVolumes3D& volumes, const ProbeRays3D& rays) noexcept;

    [[nodiscard]] Box getBox(const Stance& stance, const math::DVec3& middle, std::size_t level) const noexcept;
    void shift(ProbeRays3D& rays, std::size_t level);
    void turn(ProbeRays3D& rays);

    // Whether a probe of a box may stand farther from its place in another one than half a cell.
    [[nodiscard]] bool isFar(const Box& from, const Box& to) const noexcept;
    [[nodiscard]] ProbeRays3D::Move makeMove(const Box& from, std::size_t source, const Box& to, std::size_t level) const;
    [[nodiscard]] static std::array<float, 4> pack(math::Vec3 value, float last) noexcept;

    // Marks the heights of the probes of a level that lie in a range of its state.
    void addChanged(Level& level, int first, int count) const noexcept;

    void startPass() noexcept;
    void finishPass() noexcept;

    // The turn of the rays of a pass, from a sequence that covers the rotations evenly, so every pass looks between the rays of those before it and two runs of an app look the same way.
    [[nodiscard]] static std::array<float, 4> getTurn(std::uint32_t number) noexcept;

    graphics::Device& device;
    graphics::Buffer state;

    // The state that a grid which turns took its light from last, which it hands the light back to at the next turn.
    graphics::Buffer before;
    std::array<int, 3> counts{};
    std::vector<Level> levels;

    // How the grid stands, and how the light of the state does once the state holds any.
    Stance stance;
    std::optional<Stance> held;

    // Whether a level moved since the rays took its place, and whether the light waits for room in a frame to come along.
    bool moved = false;
    bool waits = false;
    std::array<std::array<float, 4>, 9> surroundings{};
    std::optional<Subject> subject;
    ProbeRays3D::Settings settings;
    TraceScene3D* scene = nullptr;

    // The next probe of the pass that runs, the passes since the grid began, the passes that are left to spread the last change, those that averaged the light since, and the place of the next pass in the sequence of the turns.
    int cursor = 0;
    int passes = 0;
    int spreading = 0;
    int averaged = 0;
    std::uint32_t sequence = 0;
};

} // namespace haylen::graphics3d
