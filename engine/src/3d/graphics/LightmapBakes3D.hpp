#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "3d/graphics/LightmapRegion3D.hpp"
#include "3d/graphics/LightmapTexels3D.hpp"
#include "3d/graphics/PathPace3D.hpp"
#include "3d/graphics/TraceMesh3D.hpp"
#include "3d/graphics/TraceScene3D.hpp"
#include "haylen/3d/graphics/LightmapBake3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
class JobSystem;
} // namespace haylen::core

namespace haylen::graphics {
class Device;
class FrameComposer;
} // namespace haylen::graphics

namespace haylen::graphics3d {

class Shaders3D;
class TraceMeshes3D;

// The lightmaps that the app bakes while it runs. One bake runs at a time: a scene of its world for rays is made once, a worker finds the points of the mesh that the texels stand for, the paths of `lightmapbake3d.glsl` gather the light of one part of the texels after the other, a few in each frame, and a worker takes the noise out of the whole.
class LightmapBakes3D final {
  public:
    using Callback = std::function<void(core::Result<LightmapBake3D::Result> lightmap)>;
    using Progress = std::function<void(float share)>;

    // The light of the environment that the paths meet: its cube with the revision of what it holds, its turn, and how much of it lights.
    struct Sky {
        gpu::Device::Image cube{};
        std::array<float, 4> turn{0.0F, 0.0F, 0.0F, 1.0F};
        float light = 0.0F;
        std::uint32_t revision = 0;

        friend bool operator==(const Sky&, const Sky&) = default;
    };

    // What a frame brings to the bake that runs: the lights of its world in their order as the air of the sky leaves them, its sky, whether that sky still draws, and the last times that the frames took.
    struct Frame {
        std::uint64_t number = 0;
        std::span<const lighting3d::Light3D> lights{};
        std::optional<Sky> sky{};
        bool skyWaits = false;
        std::optional<gpu::Device::GpuFrameTime> gpuTime{};
        double interval = 0.0;
    };

    LightmapBakes3D(graphics::Device& graphics, graphics::FrameComposer& frames, core::JobSystem& workers, const Shaders3D& packages) noexcept;

    // Throws `std::invalid_argument` for options out of range, an instance that takes no lightmap and lights that the world does not hold.
    void add(std::shared_ptr<RenderWorld3D> world, MeshInstance3D instance, LightmapBake3D options, Callback done, Progress progress, core::Lifetime owner);

    // Lets go of the bakes whose owner ended.
    void collect();

    // Tells how far the bake that runs came, and hands a bake that ended to who asked for it.
    void deliver();

    // The world of the bake that runs with the place of its instance there, or no world while none runs.
    struct Subject {
        std::shared_ptr<RenderWorld3D> world{};
        math::Vec3 place{};
    };

    [[nodiscard]] Subject getSubject() const;

    // Takes the bake that runs one frame further before the passes of the frame.
    void update(const Frame& frame, TraceMeshes3D& meshes);

    // Ends the bake that runs with the failure that says why it cannot go on.
    void fail(core::Failure failure);

    // Whether the frame has paths to follow, and follows them, after the last of which it asks for the light of the part.
    [[nodiscard]] bool isTracing() const noexcept {
        return !runs.empty();
    }

    void trace();

    [[nodiscard]] bool isBaking() const noexcept {
        return !bakes.empty();
    }

    // Lets go of what a lost GPU device held, so the bake that runs starts over.
    void forget() noexcept;

  private:
    using Words = TraceMesh3D::Words;

    // The uniform block of a run, laid out under the std140 rules as `lightmapbake3d_params` declares it.
    struct Settings {
        std::array<float, 4> skyTurn{0.0F, 0.0F, 0.0F, 1.0F};
        std::array<float, 4> sky{};
        std::array<std::int32_t, 4> lights{};
        std::array<std::int32_t, 4> surface{};
        std::array<std::int32_t, 4> run{};
        std::array<std::int32_t, 4> paths{};
    };

    struct Programs {
        Programs(graphics::Device& graphics, const Shaders3D& packages);

        graphics::Shader shader;
        graphics::ComputeProgram sky;
        graphics::ComputeProgram trace;
    };

    struct Bake {
        std::shared_ptr<RenderWorld3D> world{};
        MeshInstance3D instance{};
        LightmapBake3D options{};
        Callback done{};
        Progress progress{};
        core::Lifetime owner{};
        float told = -1.0F;

        // What the bake ended with, or nothing while it runs.
        std::optional<core::Result<LightmapBake3D::Result>> ended{};
    };

    // The mesh with the points of its texels and the places of those that a filter reads, which workers share.
    struct Surface {
        MeshData3D data{};
        std::optional<LightmapTexels3D> texels{};
        std::vector<std::uint32_t> covered{};
    };

    // What a worker makes of the mesh at the start, its surface with the region that takes the light of its texels.
    struct Placed {
        std::shared_ptr<const Surface> surface{};
        LightmapRegion3D region{};
    };

    // The vectors that `lightmapbake3d.glsl` reads for a part of the texels, with the normal of each.
    struct Points {
        std::vector<Words> vectors{};
        std::vector<math::Vec3> normals{};
    };

    // The bake that runs. Everything that it waits for belongs to its lifetime, so nothing arrives after it ended or started over.
    struct Work {
        Work(graphics::Device& graphics, graphics::FrameComposer& frames, core::JobSystem& workers, const Shaders3D& packages, TraceMeshes3D& meshes, std::uint32_t seenLayers);

        TraceScene3D scene;
        std::vector<lighting3d::Light3D> lights{};
        std::size_t bakedLights = 0;
        bool placed = false;
        math::Mat4 place{};
        std::uint32_t flags = 0;
        std::uint32_t layers = 0;
        bool meshed = false;
        std::shared_ptr<const Surface> surface{};
        LightmapRegion3D region{};

        // The part of the covered texels that traces, with its points once they are there, the sample that every texel of it follows and the texel that is next, and whether its light is on the way back from the GPU.
        std::size_t part = 0;
        std::optional<Points> points{};
        bool tracing = false;
        bool reading = false;
        int sample = 0;
        std::size_t cursor = 0;

        // The blocks of the runs of a frame, and the table of the sky with the points and the sums of the texels of the first part, the largest one, once it starts.
        graphics::Buffer params{};
        graphics::Buffer tables{};
        graphics::Buffer sums{};

        std::optional<Sky> sky{};
        bool skyWritten = false;
        core::LifetimeSource owner{};
    };

    // The texels of a part, which the buffers hold, and the paths of one dispatch, which a slow GPU follows well within the time after which its driver gives up on it.
    static constexpr std::size_t kPartTexels = 65536;
    static constexpr std::size_t kMostRunPaths = 65536;
    static constexpr std::size_t kMostRuns = 64;
    static constexpr std::size_t kGroup = 64;

    // The vectors of the table of the sky, those that place a texel and those of its sums, as the shader counts them.
    static constexpr std::size_t kSkyVectors = 1024;
    static constexpr std::size_t kTexelVectors = LightmapTexels3D::kPoints + 1;
    static constexpr std::size_t kSumVectors = 2;
    static constexpr std::size_t kTablesSlot = 6;
    static constexpr std::size_t kSumsSlot = 7;
    static constexpr std::uint32_t kReceivesShadows = 2;

    // The share of the paths of a texel that meet the back of a wall from which on the texel lies inside it.
    static constexpr float kInside = 0.5F;

    void dropWork() noexcept;
    static void checkInstance(const RenderWorld3D& world, MeshInstance3D instance, const LightmapBake3D& options);
    [[nodiscard]] static int countSamples(const LightmapBake3D& options) noexcept;

    // The covered texels of a part, which are none past the last one.
    [[nodiscard]] static std::span<const std::uint32_t> getPart(const Surface& surface, std::size_t part) noexcept;
    [[nodiscard]] float getShare() const noexcept;

    // Orders the lights for the paths, those whose direct light the texels take before the others.
    static void takeLights(const Bake& bake, std::span<const lighting3d::Light3D> lights, Work& run);

    // Brings the scene up to date and keeps what the world holds in the moment that the scene shows. Returns whether rays may read it.
    [[nodiscard]] bool followScene(const Bake& bake, const Frame& frame);

    // Finds the vertices of the mesh and then its texels on a worker. Returns whether they are there.
    [[nodiscard]] bool followSurface(const Bake& bake, TraceMeshes3D& meshes, const Frame& frame);
    [[nodiscard]] static Placed makeSurface(const TraceMesh3D& mesh, const math::Mat4& place, int width, int height);
    [[nodiscard]] static math::Vec3 unpackDirection(std::uint32_t packed) noexcept;
    void takeSurface(Placed placed);

    void askPoints(std::size_t part);
    [[nodiscard]] static Points makePoints(const Surface& surface, std::span<const std::uint32_t> texels);
    void startPart();

    // Shares the paths of the frame out into runs.
    void plan(const LightmapBake3D& options);
    [[nodiscard]] Settings makeSettings(const LightmapBake3D& options) const;
    void writeRuns();
    void readPart();
    void takePart(std::span<const std::uint8_t> bytes);
    void finish();

    // Puts what the bake was doing before the sentence of a failure, which keeps its code.
    [[nodiscard]] static core::Failure explain(std::string_view step, core::Failure failure);

    [[nodiscard]] static LightmapBake3D::Result makeResult(const LightmapRegion3D& region);

    graphics::Device& device;
    graphics::FrameComposer& composer;
    core::JobSystem& jobs;
    const Shaders3D& shaders;

    // The bake at the front runs, unless it ended.
    std::vector<Bake> bakes;
    std::optional<Programs> programs;
    PathPace3D pace;

    // The runs that the frame planned until it follows them, and whether the last frame followed any.
    std::vector<Settings> runs;
    bool traced = false;
    std::vector<std::byte> blocks;
    std::unique_ptr<Work> work;
};

} // namespace haylen::graphics3d
