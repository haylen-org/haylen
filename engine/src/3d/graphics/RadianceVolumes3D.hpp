#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "3d/graphics/LiveProbes3D.hpp"
#include "3d/graphics/RadianceVolume3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
} // namespace haylen::graphics

namespace haylen::graphics3d {

class RenderWorld3D;
class TraceScene3D;

// The volumes of voxels around the cameras whose views read them, with the programs of `voxels3d.glsl` that fill and light their blocks. Views of one world whose volumes would lie close together share one, and a volume that no view reads any more leaves after a while.
class RadianceVolumes3D final {
  public:
    // The blocks of a frame count so many times until the app shows its first complete frame.
    static constexpr int kFirstBlocks = 4;

    RadianceVolumes3D(graphics::Device& graphics, graphics::FrameComposer& frames, const Shaders3D& packages) noexcept;

    // Starts a frame, which lets go of the volumes that no view read for a while.
    void beginFrame(std::uint64_t value);

    // Takes the volume of a view of the frame around a point of the world, and returns its place among the volumes, which holds for the frame.
    [[nodiscard]] std::size_t claim(const RenderWorld3D& world, const math::DVec3& center, float voxelSize, int resolution);

    // Plans the blocks of the volumes that the frame claimed, at most so many with surfaces together. Runs once the scenes of the worlds are up to date.
    void plan(std::span<const LiveProbes3D::World> worlds, int blocksPerFrame, bool first);

    // Fills and lights the blocks of the frame.
    void render();

    // A volume as an effect reads it, from an origin of its world, or nothing while it holds too little light to show.
    [[nodiscard]] std::optional<ViewEffect3D::Voxels> find(std::size_t place, const math::DVec3& origin) const;

    // The volume of the frame that shows the light of a world and holds the whole box around a middle, of a size along the axes of the world, or null where none does.
    [[nodiscard]] const RadianceVolume3D* findAround(const RenderWorld3D& world, const math::DVec3& middle, const math::Vec3& size) const noexcept;

    // Whether blocks of the volume change in this frame.
    [[nodiscard]] bool isChanging(std::size_t place) const noexcept {
        return entries[place].volume->getBlocks().isChanging();
    }

    // Whether a volume that the frame claimed has no light to show yet.
    [[nodiscard]] bool isWaiting() const noexcept;

    // Whether a volume that the last drawn frame claimed still takes surfaces or light.
    [[nodiscard]] bool isWorking() const noexcept;

    // The volumes of the frame whose world the device cannot hold as a scene.
    [[nodiscard]] std::size_t countUntraced() const noexcept;

    // Lets go of every volume, since its images went with their GPU device.
    void forget() noexcept;

  private:
    // The uniform block of a run, laid out under the std140 rules as `voxels3d_params` declares it.
    struct Settings {
        std::array<float, 4> skyTurn{0.0F, 0.0F, 0.0F, 1.0F};
        std::array<float, 4> sky{};
        std::array<std::int32_t, 4> lights{};
        std::array<float, 4> corner{};
        std::array<std::int32_t, 4> counts{};
        std::array<std::int32_t, 4> start{};
        std::array<std::int32_t, 256> blocks{};
    };

    // Why a volume holds nothing to show: its world has no surface, the device cannot trace it, or its scene is on its way.
    enum class State : std::uint8_t {
        Working,
        Preparing,
        Empty,
        Untraced,
    };

    struct Entry {
        const RenderWorld3D* world = nullptr;
        float voxelSize = 0.0F;
        int resolution = 0;
        math::DVec3 center{};
        std::uint64_t usedFrame = 0;
        State state = State::Preparing;
        std::unique_ptr<RadianceVolume3D> volume{};
    };

    // A dispatch over some blocks of a level.
    struct Run {
        const Entry* entry = nullptr;
        TraceScene3D* scene = nullptr;
        gpu::Device::Image sky{};
        int level = 0;
        int blocks = 0;
        std::size_t slot = 0;
    };

    struct Programs {
        Programs(graphics::Device& graphics, const Shaders3D& packages);

        [[nodiscard]] bool isReady(graphics::Device& graphics) const;

        graphics::Shader shader;
        graphics::ComputeProgram fill;
        graphics::ComputeProgram light;
        graphics::ComputeProgram shrink;
    };

    // Whether the volume of an entry holds enough light to show.
    [[nodiscard]] static bool shows(const Entry& entry) noexcept {
        return entry.state == State::Working && entry.volume->getBlocks().isComplete();
    }

    static constexpr std::uint64_t kKeptFrames = 120;

    // The numbers of a run stand before those of its volume in one slot of the buffer.
    static constexpr std::size_t kVolumeOffset = 5 * gpu::Device::kUniformBufferAlignment;
    static constexpr std::size_t kSlotBytes = 6 * gpu::Device::kUniformBufferAlignment;
    static_assert(sizeof(Settings) <= kVolumeOffset && kVolumeOffset + sizeof(ViewEffect3D::Voxels::Block) <= kSlotBytes, "The numbers of a run and of its volume fit their slot.");

    static constexpr int kGroupsOfBlock = 8;
    static constexpr std::size_t kSurfacesSlot = 2;
    static constexpr std::size_t kNormalsSlot = 3;

    [[nodiscard]] static std::uint64_t getLightKey(const LiveProbes3D::World& world) noexcept;
    void add(std::vector<Run>& runs, const Entry& entry, const LiveProbes3D::World& world, const ViewEffect3D::Voxels::Block& numbers, int level, std::span<const std::int32_t> blocks);
    [[nodiscard]] gpu::Device::BufferRange getSettings(const Run& run) const noexcept;
    void upload();

    graphics::Device& device;
    graphics::FrameComposer& composer;
    const Shaders3D& shaders;
    std::vector<Entry> entries;
    std::uint64_t frame = 0;
    bool lost = false;
    std::optional<Programs> programs;
    graphics::Buffer params;
    std::vector<std::byte> bytes;
    std::vector<Run> fills;
    std::vector<Run> lights;
};

} // namespace haylen::graphics3d
