#include "gpu/opengl/UploadRing.hpp"

#include <algorithm>
#include <bit>
#include <stdexcept>

namespace haylen::gpu::opengl {

UploadRing::UploadRing(Context& owner, std::size_t regions) : context(owner), gl(owner.gl), state(owner.state), regionCount(regions), used(regions) {
    allocate(kInitialRegionSize);
}

UploadRing::~UploadRing() {
    if (context.isLost()) {
        return;
    }

    release();
}

void UploadRing::allocate(std::size_t size) {
    regionSize = size;
    cursor = region * regionSize;
    gl.genBuffers(1, &buffer);
    state.bindBuffer(Gl::kCopyReadBuffer, buffer);

    const auto total = static_cast<Gl::SizeiPtr>(getSize());
    if (!gl.getFeatures().bufferStorage) {
        gl.bufferData(Gl::kCopyReadBuffer, total, nullptr, Gl::kStreamDraw);
        return;
    }

    const Gl::Bitfield flags = Gl::kMapWriteBit | Gl::kMapPersistentBit | Gl::kMapCoherentBit;
    gl.bufferStorage(Gl::kCopyReadBuffer, total, nullptr, flags);
    persistentMemory = static_cast<std::byte*>(gl.mapBufferRange(Gl::kCopyReadBuffer, 0, total, flags));
    if (persistentMemory == nullptr) {
        throw std::runtime_error("The OpenGL context could not map the buffer that uploads data to the GPU.");
    }
}

// Deleting the buffer unmaps it, and OpenGL keeps it until the copies the GPU has yet to make from it finished.
void UploadRing::release() noexcept {
    if (buffer == 0) {
        return;
    }

    gl.deleteBuffers(1, &buffer);
    state.forgetBuffer(buffer);
    buffer = 0;
    persistentMemory = nullptr;
}

void UploadRing::beginFrame(std::size_t frame) noexcept {
    region = frame % regionCount;
    cursor = region * regionSize;
    used[region] = 0;
}

void UploadRing::trim() {
    const std::size_t needed = getNeededRegionSize();
    if (needed >= regionSize) {
        return;
    }

    release();
    allocate(needed);
}

std::size_t UploadRing::getSpareBytes() const noexcept {
    return (regionSize - std::min(regionSize, getNeededRegionSize())) * regionCount;
}

std::size_t UploadRing::getNeededRegionSize() const noexcept {
    const std::size_t largest = std::ranges::max(used);
    return std::max(kInitialRegionSize, std::bit_ceil(align(largest)));
}

UploadRing::Slice UploadRing::map(std::size_t size) {
    const std::size_t start = align(cursor);
    if (start + size > (region + 1) * regionSize) {
        release();
        allocate(std::max(regionSize * 2, align(size)));
        return map(size);
    }

    cursor = start + size;
    used[region] = cursor - region * regionSize;

    if (persistentMemory != nullptr) {
        return {.data = persistentMemory + start, .offset = start};
    }

    state.bindBuffer(Gl::kCopyReadBuffer, buffer);
    const Gl::Bitfield access = Gl::kMapWriteBit | Gl::kMapUnsynchronizedBit | Gl::kMapInvalidateRangeBit;
    auto* data = static_cast<std::byte*>(gl.mapBufferRange(Gl::kCopyReadBuffer, static_cast<Gl::IntPtr>(start), static_cast<Gl::SizeiPtr>(size), access));
    if (data == nullptr) {
        throw std::runtime_error("The OpenGL context could not map the buffer that uploads data to the GPU.");
    }

    return {.data = data, .offset = start};
}

void UploadRing::unmap() {
    if (persistentMemory != nullptr) {
        return;
    }

    state.bindBuffer(Gl::kCopyReadBuffer, buffer);
    gl.unmapBuffer(Gl::kCopyReadBuffer);
}

} // namespace haylen::gpu::opengl
