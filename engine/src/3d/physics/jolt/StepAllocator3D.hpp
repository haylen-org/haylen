#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Core/TempAllocator.h>

#include <atomic>
#include <cstddef>
#include <memory>

namespace haylen::physics3d::jolt {

// The memory that the steps of a world work in, one block that every step reuses. A step that needs more than the block still runs on memory it allocates for the rest, and the block then grows to what that step needed, so the next steps fit in it again.
class StepAllocator3D final : public JPH::TempAllocator {
  public:
    explicit StepAllocator3D(std::size_t size);

    void* Allocate(JPH::uint size) noexcept override;
    void Free(void* address, JPH::uint size) noexcept override;

    // Grows the block to what the steps since the last call needed, at least twice its size, when they needed more than it holds. It runs between steps, while nothing of the block is in use.
    void fit();

    [[nodiscard]] std::size_t getSize() const noexcept {
        return size;
    }

    // The most bytes that any step needed.
    [[nodiscard]] std::size_t getPeak() const noexcept {
        return peak.load(std::memory_order_relaxed);
    }

  private:
    void notePeak(std::size_t used) noexcept;

    std::size_t size;
    std::unique_ptr<JPH::TempAllocatorImpl> block;
    std::atomic<std::size_t> outside = 0;
    std::atomic<std::size_t> peak = 0;
};

} // namespace haylen::physics3d::jolt
