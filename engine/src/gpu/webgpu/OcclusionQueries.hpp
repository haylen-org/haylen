#pragma once

#include <webgpu/webgpu.h>

#include <array>
#include <cstddef>
#include <cstdint>

#include "gpu/QueryResults.hpp"

namespace haylen::gpu::webgpu {

// A set of occlusion queries of WebGPU. The queries of a frame resolve into a buffer that the CPU maps a few frames later, so reading them never waits for the GPU, and a frame that finds every such buffer in use leaves its queries without an answer. A buffer that is destroyed ends its mapping before the call returns, so the callbacks of the mappings never outlive the set.
class OcclusionQueries final {
  public:
    OcclusionQueries(WGPUDevice device, int count);
    OcclusionQueries(const OcclusionQueries&) = delete;
    OcclusionQueries& operator=(const OcclusionQueries&) = delete;
    ~OcclusionQueries();

    [[nodiscard]] WGPUQuerySet getQuerySet() const noexcept {
        return queries;
    }

    [[nodiscard]] QueryResults& getResults() noexcept {
        return results;
    }

    [[nodiscard]] const QueryResults& getResults() const noexcept {
        return results;
    }

    // Notes that the frame that records runs the query.
    void run(int index);

    // Resolves the queries of the frame into its buffer, before the commands of the frame are finished.
    void resolve(WGPUCommandEncoder encoder) noexcept;

    // Maps the buffer of the frame once the frame is submitted, and moves on to the next one.
    void submitted() noexcept;

    // Reads the answers of the frames whose mapping finished, the oldest first, which frees their buffers.
    void collect();

  private:
    // The frames whose queries can wait for their mapping at once.
    static constexpr std::size_t kSlots = 3;

    enum class State : std::uint8_t {
        Free,
        Mapping,
        Mapped,
        Failed,
    };

    static void receiveMapping(WGPUMapAsyncStatus status, WGPUStringView message, void* first, void* second);

    [[nodiscard]] std::size_t getBytes() const noexcept {
        return static_cast<std::size_t>(results.getCount()) * sizeof(std::uint64_t);
    }

    [[nodiscard]] bool isRecorded() const noexcept {
        return states[current] == State::Free && !results.getRun(current).empty();
    }

    QueryResults results;
    WGPUQuerySet queries = nullptr;
    WGPUBuffer resolved = nullptr;
    std::array<WGPUBuffer, kSlots> readbacks{};
    std::array<State, kSlots> states{};
    std::size_t current = 0;
};

} // namespace haylen::gpu::webgpu
