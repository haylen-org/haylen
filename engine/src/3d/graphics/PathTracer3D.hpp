#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "3d/graphics/EnvironmentBaker3D.hpp"
#include "3d/graphics/PathPace3D.hpp"
#include "3d/graphics/TraceScene3D.hpp"
#include "3d/graphics/ViewRays3D.hpp"
#include "haylen/3d/graphics/PathTracing3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
class PipelineWaits;
} // namespace haylen::graphics

namespace haylen::graphics3d {

class Camera3D;
class RenderWorld3D;

// The image of one view whose camera traces paths, which gathers a few more paths for its pixels in every frame, as `pathtrace3d.glsl` follows them through the scene of its world, and starts over once anything that it shows changes.
class PathTracer3D final {
  public:
    // The programs that every tracer of a renderer shares.
    class Programs final {
      public:
        Programs(graphics::Device& graphics, const Shaders3D& packages);

        // Whether the programs compiled, which the first call starts in the background.
        [[nodiscard]] bool isReady(graphics::Device& graphics) const;

      private:
        friend class PathTracer3D;

        graphics::Shader shader;
        graphics::ComputeProgram sky;
        graphics::ComputeProgram trace;
        graphics::ComputeProgram smooth;
    };

    // The light of the environment that the paths meet: its cube with the last of its mip levels, the number of its bake with the count of the changes of its sky, its turn, and how much of it lights diffusely and in reflections. The same sky may move on into another cube with the time alone, whose light the paths that follow take without starting over.
    struct Sky {
        gpu::Device::Image cube{};
        std::array<float, 4> turn{0.0F, 0.0F, 0.0F, 1.0F};
        float diffuse = 0.0F;
        float reflected = 0.0F;
        int lastLevel = 0;
        std::uint32_t number = 0;
        std::uint32_t revision = 0;

        friend bool operator==(const Sky& first, const Sky& second) noexcept {
            return first.turn == second.turn && first.diffuse == second.diffuse && first.reflected == second.reflected && first.lastLevel == second.lastLevel && first.number == second.number && first.revision == second.revision;
        }
    };

    // What the image shows of a world besides its scene, as the app set it: the version of its lights, and the environment that a camera sees with its version and the turn that the world gives it.
    struct Surroundings {
        std::uint64_t lights = 0;
        std::uint32_t environment = 0;
        std::uint32_t environmentVersion = 0;
        math::Quat turn = math::Quat::identity();

        [[nodiscard]] static Surroundings find(const RenderWorld3D& world, const Camera3D& camera) noexcept;

        friend bool operator==(const Surroundings&, const Surroundings&) = default;
    };

    // What the image of a frame shows, with the place of the lights of the view among the lists of the scene, through the matrices of a camera without jitter, and the last times that the frames took.
    struct Frame {
        const PathTracing3D& options;
        const TraceScene3D& scene;
        std::size_t lightList = 0;
        const math::Mat4& viewMatrix;
        const math::Mat4& projection;
        float nearPlane = 0.0F;
        int width = 0;
        int height = 0;
        std::uint32_t layers = 0;
        Surroundings surroundings{};
        std::optional<Sky> sky{};

        // Why the camera of the view cannot trace, or empty for one that can.
        std::string_view refusal{};
        bool worldChanged = false;
        std::optional<gpu::Device::GpuFrameTime> gpuTime;
        double interval = 0.0;
    };

    // The pass that the image draws into, and how the pass keeps light.
    struct Target {
        gpu::Device::PixelFormat format{};
        gpu::Device::PixelFormat depthFormat{};
        int samples = 1;
        float exposure = 1.0F;
        bool compresses = false;
        bool fitsGamut = false;

        // The block of the lights of the view, which holds its fog, and the cells of the grid of that fog.
        gpu::Device::Buffer lights{};
        gpu::Device::Buffer fogCells{};
    };

    // Whether the device runs the programs of the paths and of the pass that shows them.
    [[nodiscard]] static bool runs(const gpu::Device::Capabilities& capabilities) noexcept;

    // Takes the table of the linearly transformed cosines that the programs read the sheen from.
    PathTracer3D(graphics::Device& graphics, std::span<const float> cosines);

    // Plans the paths of the frame and writes what they read, before the passes of the frame.
    void update(const Programs& programs, const Frame& frame);

    // Follows the paths of the frame in a compute pass, once the environments and the textures of the scene drew.
    void trace(const Programs& programs, graphics::FrameComposer& composer, const TraceScene3D& scene);

    // Draws the image over what the pass holds, multiplied by its coverage.
    void draw(const Programs& programs, graphics::PipelineWaits& waits, const Target& target);

    // Whether every pixel holds a sample, so the image takes the place of the surfaces that its paths meet.
    [[nodiscard]] bool shows() const noexcept {
        return samples > 0;
    }

    // Whether the image of the next frame differs from this one while nothing else changes.
    [[nodiscard]] bool isGathering() const noexcept {
        return progress.state == PathTracing3D::State::Preparing || progress.state == PathTracing3D::State::Tracing;
    }

    // Whether the frame began the image over, or left a world that moves.
    [[nodiscard]] bool startedOver() const noexcept {
        return restarted;
    }
    [[nodiscard]] const PathTracing3D::Progress& getProgress() const noexcept {
        return progress;
    }

    // Whether the last frame planned the image for the world and the camera as they are now, so its progress tells of what the next frame would show. The scene is that of the world, or null while the world has none.
    [[nodiscard]] bool isCurrent(const RenderWorld3D& world, const Camera3D& camera, const TraceScene3D* scene) const noexcept;

  private:
    // Everything that an image depends on besides the count of its samples.
    struct Subject {
        math::Mat4 viewMatrix{};
        math::Mat4 projection{};
        float nearPlane = 0.0F;
        int width = 0;
        int height = 0;
        int bounces = 0;
        std::uint32_t layers = 0;
        std::uint64_t sceneRevision = 0;
        std::uint64_t lights = 0;
        std::optional<Sky> sky;

        friend bool operator==(const Subject&, const Subject&) = default;
    };

    // The uniform block of the paths, laid out under the std140 rules as `pathtrace3d_params` declares it.
    struct ParamsBlock {
        ViewRays3D rays;
        std::array<float, 4> skyTurn{0.0F, 0.0F, 0.0F, 1.0F};
        std::array<float, 4> sky{};
        std::array<std::int32_t, 4> image{};
        std::array<std::int32_t, 4> sample{};
        std::array<std::int32_t, 4> lights{};
    };

    struct SmoothBlock {
        std::array<std::int32_t, 4> image{};
        std::array<float, 4> settings{};
    };

    struct ShowBlock {
        std::array<std::int32_t, 4> image{};
        std::array<float, 4> settings{};
    };

    // A run of tiles that take one more sample.
    struct Dispatch {
        int firstTile = 0;
        int tiles = 0;
        int sample = 0;
    };

    static constexpr int kTileSide = 8;
    static constexpr int kTilePaths = kTileSide * kTileSide;

    // A dispatch follows no more paths than a slow GPU takes well within the time after which its driver gives up on it, and a frame plans no more dispatches than its blocks have room for.
    static constexpr int kDispatchTiles = 65536 / kTilePaths;
    static constexpr std::size_t kMostDispatches = 64;
    static constexpr std::size_t kSmoothSlot = kMostDispatches;

    // The bytes of a pixel in the sums and in each image of the smoothing, whose passes read lookups 1, 2, 4, 8 and 16 pixels apart, one pass in a frame.
    static constexpr std::size_t kSumBytes = 32;
    static constexpr std::size_t kSmoothedBytes = 16;
    static constexpr int kSmoothPasses = 5;

    // The vectors of the sums of the sky in front of the cosines in the tables, and the slots of the programs.
    static constexpr std::size_t kSkyVectors = 1024;
    static constexpr std::size_t kVectorBytes = 16;
    static constexpr std::size_t kTablesSlot = 6;
    static constexpr std::size_t kSumsSlot = 7;
    static constexpr int kShowStorages = 3;
    static constexpr int kShowBlock = 0;
    static constexpr int kTurnBlock = 1;
    static constexpr int kRaysBlock = 2;
    static constexpr int kLightsBlock = 3;
    static constexpr std::size_t kFogStorage = 5;

    void restart() noexcept;
    void report(PathTracing3D::State state, std::string_view reason = {});
    [[nodiscard]] static int countTiles(int side) noexcept;

    // Makes the sums of the pixels. Returns whether one buffer of the device holds them.
    [[nodiscard]] bool reserve(int width, int height);
    void plan(int most);
    void writeBlocks(const Frame& frame);
    [[nodiscard]] ParamsBlock makeBlock(const Frame& frame) const;
    void smooth(const Programs& programs, graphics::FrameComposer& composer);

    graphics::Device& device;
    PathPace3D pace;
    PathTracing3D::Progress progress;
    Subject subject;
    Surroundings surroundings;
    ViewRays3D rays;
    graphics::Buffer params;
    graphics::Buffer tables;
    graphics::Buffer sums;
    std::array<graphics::Buffer, 2> smoothed;
    std::vector<Dispatch> dispatches;
    std::vector<std::byte> blocks;

    // The samples that every pixel holds, the first tile that the next one has yet to reach, and the passes of the smoothing that ran.
    int samples = 0;
    int cursor = 0;
    int passes = 0;
    bool smoothing = false;
    bool skyStale = true;
    bool restarted = false;

    // Whether the camera of the last frame cannot trace, whatever its world holds.
    bool refusesCamera = false;
};

} // namespace haylen::graphics3d
