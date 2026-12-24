#include "3d/physics/jolt/StepAllocator3D.hpp"

#include <Jolt/Core/Memory.h>

#include <algorithm>

namespace haylen::physics3d::jolt {

StepAllocator3D::StepAllocator3D(std::size_t bytes) : size(bytes), block(std::make_unique<JPH::TempAllocatorImpl>(bytes)) {}

// The memory outside the block counts toward what the step needed, so the block grows to hold all of it.
void* StepAllocator3D::Allocate(JPH::uint bytes) noexcept {
    if (!block->CanAllocate(bytes)) {
        const std::size_t aligned = JPH::AlignUp(bytes, JPH_RVECTOR_ALIGNMENT);
        const std::size_t taken = outside.fetch_add(aligned, std::memory_order_relaxed) + aligned;
        notePeak(block->GetUsage() + taken);
        return JPH::AlignedAllocate(bytes, JPH_RVECTOR_ALIGNMENT);
    }

    void* address = block->Allocate(bytes);
    notePeak(block->GetUsage() + outside.load(std::memory_order_relaxed));
    return address;
}

void StepAllocator3D::Free(void* address, JPH::uint bytes) noexcept {
    if (address != nullptr && !block->OwnsMemory(address)) {
        outside.fetch_sub(JPH::AlignUp(bytes, JPH_RVECTOR_ALIGNMENT), std::memory_order_relaxed);
        JPH::AlignedFree(address);
        return;
    }

    block->Free(address, bytes);
}

void StepAllocator3D::fit() {
    const std::size_t needed = getPeak();
    if (needed <= size) {
        return;
    }

    size = std::max(needed, size * 2);
    block = std::make_unique<JPH::TempAllocatorImpl>(size);
}

void StepAllocator3D::notePeak(std::size_t used) noexcept {
    std::size_t known = peak.load(std::memory_order_relaxed);
    while (used > known && !peak.compare_exchange_weak(known, used, std::memory_order_relaxed)) {}
}

} // namespace haylen::physics3d::jolt
