#include "3d/physics/jolt/Library3D.hpp"

#include <Jolt/Jolt.h>

#include <Jolt/Core/Factory.h>
#include <Jolt/Core/Memory.h>
#include <Jolt/RegisterTypes.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <new>
#include <string_view>

#include "haylen/core/Log.hpp"

namespace haylen::physics3d::jolt {

void Library3D::initialize() {
    static std::once_flag once;
    std::call_once(once, &Library3D::setUp);
}

// The factory of Jolt lives for the whole process, since the shapes of any world may need it until the process ends.
void Library3D::setUp() {
    JPH::Allocate = &allocate;
    JPH::Reallocate = &reallocate;
    JPH::Free = &release;
    JPH::AlignedAllocate = &allocateAligned;
    JPH::AlignedFree = &releaseAligned;
    JPH_IF_ENABLE_ASSERTS(JPH::AssertFailed = &checkFailed;)
    JPH::Factory::sInstance = std::make_unique<JPH::Factory>().release();
    JPH::RegisterTypes();
}

void Library3D::failCheck(const char* expression, const char* message, const char* file, unsigned line) noexcept {
    const std::string_view detail = message != nullptr ? message : "";
    core::Log::error("Haylen hit an internal error in its 3D physics, where the check \"{}\" failed at {}:{}{}{}. Report it with the steps that led to it.", expression, file, line, detail.empty() ? "" : ": ", detail);
    std::abort();
}

bool Library3D::checkFailed(const char* expression, const char* message, const char* file, unsigned line) {
    failCheck(expression, message, file, line);
}

void* Library3D::allocate(std::size_t size) noexcept {
    return ::operator new(size);
}

void* Library3D::reallocate(void* block, std::size_t oldSize, std::size_t newSize) noexcept {
    void* moved = allocate(newSize);
    if (block != nullptr) {
        std::memcpy(moved, block, std::min(oldSize, newSize));
        release(block);
    }

    return moved;
}

void Library3D::release(void* block) noexcept {
    ::operator delete(block);
}

// The block keeps the address of the allocation it lies in just before it, since Jolt frees an aligned block without its alignment.
void* Library3D::allocateAligned(std::size_t size, std::size_t alignment) noexcept {
    std::size_t space = size + alignment;
    void* base = ::operator new(space + sizeof(void*));
    void* block = static_cast<std::byte*>(base) + sizeof(void*);
    std::align(alignment, size, block, space);
    std::memcpy(static_cast<std::byte*>(block) - sizeof(void*), &base, sizeof(void*));
    return block;
}

void Library3D::releaseAligned(void* block) noexcept {
    if (block == nullptr) {
        return;
    }

    void* base = nullptr;
    std::memcpy(&base, static_cast<std::byte*>(block) - sizeof(void*), sizeof(void*));
    ::operator delete(base);
}

} // namespace haylen::physics3d::jolt
