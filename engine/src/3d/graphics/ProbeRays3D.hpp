#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/lighting/LightProbeGrid3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
} // namespace haylen::graphics

namespace haylen::graphics3d {

class RadianceVolume3D;
class TraceScene3D;

// The programs of `lightprobes3d.glsl` with what the grids of light probes that follow their worlds share: the runs of the frame, each of which sends the rays of a range of probes and folds what they found into the state of their grid, the moves that bring the light of a state along with its grid, and the drawing of that state into the pages of the light.
class ProbeRays3D final {
  public:
    // The uniform block of a run, laid out under the std140 rules as `lightprobes3d_params` declares it.
    struct Settings {
        std::array<float, 4> skyTurn{0.0F, 0.0F, 0.0F, 1.0F};
        std::array<float, 4> sky{};
        std::array<std::int32_t, 4> lights{};
        std::array<float, 4> right{};
        std::array<float, 4> up{};
        std::array<float, 4> back{};
        std::array<float, 4> size{};
        std::array<std::int32_t, 4> counts{};
        std::array<float, 4> turn{0.0F, 0.0F, 0.0F, 1.0F};
        std::array<float, 4> shares{};
        std::array<float, 4> clear{};
        std::array<std::int32_t, 4> run{};
        std::array<std::int32_t, 4> pass{};
        std::array<std::array<float, 4>, lighting3d::LightProbeGrid3D::kMaxLevels> levels{};
        std::array<std::array<float, 4>, 9> irradiance{};
    };

    // The uniform block of a move, laid out the same way as `lightprobes3d_move_params` declares it.
    struct Move {
        std::array<float, 4> right{};
        std::array<float, 4> up{};
        std::array<float, 4> back{};
        std::array<float, 4> size{};
        std::array<std::int32_t, 4> counts{};
        std::array<std::int32_t, 4> start{};
        std::array<float, 4> oldRight{};
        std::array<float, 4> oldUp{};
        std::array<float, 4> oldBack{};
        std::array<float, 4> oldSize{};
        std::array<std::int32_t, 4> oldCounts{};
        std::array<std::int32_t, 4> oldStart{};
        std::array<float, 4> way{};
        std::array<std::int32_t, 4> cells{};
        std::array<std::array<float, 4>, 9> around{};
    };

    // The place of a level of a grid in a page: the corner and the size of its block, the heights in a column of its light or the maps of a row of what its probes see, the counts of its probes, its first probe in the state and the place there where its axes start.
    struct Sheet {
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;
        int rows = 0;
        std::array<int, 3> counts{};
        int first = 0;
        std::array<int, 3> start{};
    };

    // The bytes of the state of a probe, and the rays of one dispatch, which a slow GPU follows well within the time after which its driver gives up on it.
    static constexpr std::size_t kProbeBytes = std::size_t{31} * 16;
    static constexpr int kMostRunRays = 65536;

    // The texels along each side of the map of what a probe sees, with its border.
    static constexpr int kMapSide = 10;

    ProbeRays3D(graphics::Device& graphics, const Shaders3D& packages);

    // Whether the programs of the rays compiled, which the first call starts in the background.
    [[nodiscard]] bool isReady() const;

    // Whether the program that sends the rays through a volume of voxels compiled, which the first call starts in the background.
    [[nodiscard]] bool canMarch() const;

    // Starts the runs of a frame.
    void begin() noexcept {
        blocks.clear();
        runs.clear();
        moves.clear();
    }

    // Whether a run or a move that waits to be sent changes the light of a state.
    [[nodiscard]] bool changes(gpu::Device::Buffer state) const noexcept {
        const auto writes = [state](const auto& waiting) { return waiting.state == state; };
        return std::ranges::any_of(runs, writes) || std::ranges::any_of(moves, writes);
    }

    // Whether the frame has room for so many more runs and moves.
    [[nodiscard]] bool hasRoom(std::size_t count = 1) const noexcept {
        return runs.size() + moves.size() + count <= kMostRuns;
    }

    // Adds a move, which brings the light into a state before any run of the frame, from the state that held it before or, for an invalid one, from the state itself.
    void add(const Move& move, gpu::Device::Buffer before, gpu::Device::Buffer state);

    // Adds a run through a scene that stands, or through a volume of voxels that holds its surfaces, whose sky is an invalid image for a world without one.
    void add(const Settings& settings, TraceScene3D& scene, const RadianceVolume3D* volume, gpu::Device::Image sky, gpu::Device::Buffer state);

    // Writes the blocks of the moves and the runs before the passes of the frame.
    void upload();

    // Moves the light, then sends the rays of the runs in their order, each of which reads the light that those before it folded.
    void trace(graphics::FrameComposer& composer);

    // Draws the light that shows of every probe, or what the probes of the rows of maps see, into the pass of their page.
    void drawLight(graphics::FrameComposer& composer, gpu::Device::Buffer state, const Sheet& sheet);
    void drawSight(graphics::FrameComposer& composer, gpu::Device::Buffer state, const Sheet& sheet, int firstRow, int rows);

  private:
    struct Run {
        TraceScene3D* scene = nullptr;
        const RadianceVolume3D* volume = nullptr;
        gpu::Device::Image sky{};
        gpu::Device::Buffer state{};
        int rays = 0;
        int probes = 0;
        std::size_t slot = 0;
        std::size_t volumeSlot = 0;
    };

    struct Moved {
        gpu::Device::Buffer before{};
        gpu::Device::Buffer state{};
        int probes = 0;
        std::size_t slot = 0;
    };

    struct PageBlock {
        std::array<std::int32_t, 4> corner{};
        std::array<std::int32_t, 4> counts{};
    };

    // The runs and the moves of a frame, each of which takes a slot for its numbers and one for those of its volume at most.
    static constexpr std::size_t kMostRuns = 128;
    static constexpr std::size_t kMostSlots = 2 * kMostRuns;
    static constexpr std::size_t kSlotBytes = 2 * gpu::Device::kUniformBufferAlignment;
    static_assert(sizeof(Settings) <= kSlotBytes && sizeof(Move) <= kSlotBytes, "The blocks of a run and of a move fit their slots.");

    static constexpr std::size_t kRayBytes = 16;
    static constexpr int kRayGroup = 64;
    static constexpr int kMoveGroup = 16;
    static constexpr std::size_t kHeldSlot = 6;
    static constexpr std::size_t kRaysSlot = 7;
    static constexpr std::size_t kSurfacesSlot = 8;
    static constexpr std::size_t kNormalsSlot = 12;

    // Writes a block into the next slot of the frame and returns the slot.
    std::size_t takeSlot(std::span<const std::byte> block);
    void bindScene(const Run& run, gpu::Device::ComputeBindings& bindings) const;
    void bindVolume(const Run& run, gpu::Device::ComputeBindings& bindings) const;
    void draw(gpu::Device::Pipeline pipeline, gpu::Device::Buffer state, const Sheet& sheet, int firstRow, int rows);

    graphics::Device& device;
    graphics::Shader shader;
    graphics::ComputeProgram traceProgram;
    graphics::ComputeProgram marchProgram;
    graphics::ComputeProgram foldProgram;
    graphics::ComputeProgram moveProgram;
    graphics::Buffer params;
    graphics::Buffer rays;
    std::vector<Run> runs;
    std::vector<Moved> moves;
    std::vector<std::byte> blocks;
};

} // namespace haylen::graphics3d
