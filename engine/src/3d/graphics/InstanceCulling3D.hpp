#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Sphere3D.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// Culls the copies of the draws of many copies of a view on the GPU, through the compute programs of the package `culling3d`: each task takes the places of the records of one draw, writes those that show one after another and counts them in the arguments of an indirect draw, so the draw runs its vertices for the copies that show alone and the CPU never goes through the copies. A task writes its places in the part of the buffer that its count reserves, whatever the other tasks keep.
class InstanceCulling3D final {
  public:
    // The fewest copies that a compute program culls, below which drawing them all costs less, and the most, which the workgroups of one dispatch reach on every device.
    static constexpr std::uint32_t kMinCopies = 512;
    static constexpr std::uint32_t kMaxCopies = 65535U * 64U;
    static constexpr std::size_t kMaxPlanes = 6;

    // What hides a copy: the planes that the task names, which a view and a cascade of shadows test before the shadows draw, or those planes and the occluders of the view, once the occluders drew.
    enum class Test : std::uint8_t {
        Planes,
        Occluders,
    };

    // The draw of a task: the place of its instance in its world with whether its copies are those of the batch of the instance and whether the stream of the draws lists their places, the first of its places with their count, the sphere of its mesh, the planes that face what shows, and its range of the indices. The renderer names the storage buffers of its records and its places once the frame wrote them.
    struct Task {
        Test test = Test::Planes;
        bool casts = false;
        bool batched = false;
        bool listed = false;
        std::uint32_t place = 0;
        std::uint32_t first = 0;
        std::uint32_t count = 0;
        math::Sphere3D sphere;
        std::array<math::Plane3D, kMaxPlanes> planes{};
        std::size_t planeCount = 0;
        std::uint32_t firstIndex = 0;
        std::uint32_t indexCount = 0;
        gpu::Device::Buffer records{};
        gpu::Device::Buffer places{};
    };

    // The view that the occluders hide copies from: its matrix, its size in pixels, the scale and the offset that turn its depths of clip space into the depths of an image, and whether its nearest depth is the largest.
    struct Sight {
        math::Mat4 viewProjection;
        int width = 1;
        int height = 1;
        float depthScale = 1.0F;
        float depthOffset = 0.0F;
        bool reversed = false;
    };

    // What a dispatch runs: the test with its pipeline, the pyramid of the occluders, which the test of the planes leaves empty, and whether the draws of the view take every copy, as a pass of two views does, so only the tasks of its shadows run.
    struct Dispatch {
        Test test = Test::Planes;
        gpu::Device::Pipeline pipeline{};
        gpu::Device::Buffer pyramid{};
        bool castsOnly = false;
    };

    void clear() noexcept;

    // Adds a task of a frame and returns its number, which its draw names.
    std::uint32_t add(const Task& task);
    [[nodiscard]] std::span<Task> getTasks() noexcept {
        return tasks;
    }
    [[nodiscard]] std::span<const Task> getTasks() const noexcept {
        return tasks;
    }
    [[nodiscard]] bool has(Test test) const noexcept;

    // Hands the GPU the blocks of the tasks and the arguments of their draws, which count no copies until a dispatch keeps some, and returns the bytes it uploaded.
    std::size_t write(graphics::Device& device, const Sight& sight);

    // Runs the tasks of the test in a compute pass of the frame, once in a frame for each test, and returns how many copies they tested.
    std::size_t dispatch(graphics::Device& device, graphics::FrameComposer& composer, const Dispatch& options);

    // The vertex buffer of the places that the tasks keep, the first place of a task in it, and the arguments of the draw of a task.
    [[nodiscard]] const graphics::Buffer& getKept() const noexcept {
        return kept;
    }
    [[nodiscard]] std::uint32_t getTarget(std::uint32_t task) const noexcept {
        return targets[task];
    }
    [[nodiscard]] gpu::Device::IndirectDraws getDraw(std::uint32_t task) const noexcept;

  private:
    // The uniform block of the programs, laid out under the std140 rules as `culling3d_params` of `culling3d.glsl` declares it.
    struct TaskBlock {
        std::array<float, 16> viewProjection{};
        std::array<std::array<float, 4>, kMaxPlanes> planes{};
        std::array<float, 4> sphere{};
        std::array<float, 4> screen{};
        std::array<std::int32_t, 4> range{};
        std::array<std::int32_t, 4> flags{};
    };

    // The words of the arguments of an indirect draw with the place of its count of copies, the invocations of a workgroup, and the slots of the block and the storage buffers.
    static constexpr std::uint32_t kArgumentWords = gpu::Device::kIndexedDrawArgumentsSize / sizeof(std::uint32_t);
    static constexpr std::uint32_t kCountWord = 1;
    static constexpr std::uint32_t kWorkgroupSize = 64;
    static constexpr std::size_t kParamsBlock = 0;
    static constexpr std::size_t kRecordsStorage = 0;
    static constexpr std::size_t kPlacesStorage = 1;
    static constexpr std::size_t kKeptStorage = 2;
    static constexpr std::size_t kArgumentsStorage = 3;
    static constexpr std::size_t kPyramidStorage = 4;

    [[nodiscard]] TaskBlock makeBlock(std::size_t index, const Sight& sight) const noexcept;
    static void grow(graphics::Device& device, graphics::Buffer& buffer, std::size_t bytes, const graphics::Buffer::Options& options);

    std::vector<Task> tasks;
    std::vector<std::uint32_t> targets;
    std::uint32_t reserved = 0;
    std::array<bool, 2> dispatched{};
    std::vector<std::byte> blocks;
    std::vector<std::uint32_t> words;
    graphics::Buffer params;
    graphics::Buffer kept;
    graphics::Buffer arguments;
};

} // namespace haylen::graphics3d
