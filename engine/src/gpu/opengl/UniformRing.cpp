#include "gpu/opengl/UniformRing.hpp"

#include <algorithm>
#include <bit>
#include <cstring>
#include <stdexcept>

namespace haylen::gpu::opengl {

UniformRing::UniformRing(Context& owner, std::size_t regionCount, std::size_t offsetAlignment) : context(owner), gl(owner.gl), state(owner.state), alignment(offsetAlignment), regions(regionCount) {}

UniformRing::~UniformRing() {
    if (context.isLost()) {
        return;
    }

    for (Region& kept : regions) {
        for (Shelf& shelf : kept.shelves) {
            for (Chunk& chunk : shelf.chunks) {
                releaseChunk(chunk);
            }
        }
    }
}

void UniformRing::beginFrame(std::size_t frame) noexcept {
    region = frame % regions.size();
    for (Shelf& shelf : regions[region].shelves) {
        shelf.used = 0;
    }

    cursor = 0;

    for (Upload& upload : uploads) {
        upload.bytes.clear();
    }
}

StateCache::UniformRange UniformRing::write(std::size_t slot, std::span<const std::byte> data) {
    Upload& upload = uploads[slot];
    if (!upload.bytes.empty() && std::ranges::equal(upload.bytes, data)) {
        return upload.range;
    }

    const Place place = gl.isWeb() ? takeBuffer(data.size()) : takeRange(data.size());
    copy(place.chunk, place.start, data);

    upload.bytes.assign(data.begin(), data.end());
    upload.range = {.buffer = place.chunk.buffer, .offset = static_cast<Gl::IntPtr>(place.start), .size = static_cast<Gl::SizeiPtr>(data.size())};
    return upload.range;
}

// The range follows the last one of the frame in its chunk, or opens the next chunk when the chunk has no room left.
UniformRing::Place UniformRing::takeRange(std::size_t size) {
    Shelf& shelf = getShelf(0);
    std::size_t start = (cursor + alignment - 1) / alignment * alignment;
    if (shelf.used == 0 || start + size > shelf.chunks[shelf.used - 1].size) {
        advance(shelf, size, kChunkSize);
        start = 0;
    }

    cursor = start + size;
    return {.chunk = shelf.chunks[shelf.used - 1], .start = start};
}

// A write into a buffer that the GPU still has to read makes the browser copy the whole buffer first, and every draw reads what was written just before it, so each write takes the next buffer of its size that the frame did not write yet.
UniformRing::Place UniformRing::takeBuffer(std::size_t size) {
    const std::size_t room = std::bit_ceil(std::max(size, kSmallestBuffer));
    Shelf& shelf = getShelf(static_cast<std::size_t>(std::countr_zero(room) - std::countr_zero(kSmallestBuffer)));
    advance(shelf, size, room);
    return {.chunk = shelf.chunks[shelf.used - 1], .start = 0};
}

UniformRing::Shelf& UniformRing::getShelf(std::size_t index) {
    std::vector<Shelf>& shelves = regions[region].shelves;
    if (index >= shelves.size()) {
        shelves.resize(index + 1);
    }

    return shelves[index];
}

// The frame moves on to the next chunk of the shelf, which an earlier frame of the region made, or which it makes when the shelf has no more or when the chunk is too small for the bytes. No range of the frame names that chunk yet, so it may be replaced.
void UniformRing::advance(Shelf& shelf, std::size_t size, std::size_t room) {
    if (shelf.used == shelf.chunks.size()) {
        shelf.chunks.push_back(makeChunk(std::max(room, size)));
    } else if (shelf.chunks[shelf.used].size < size) {
        releaseChunk(shelf.chunks[shelf.used]);
        shelf.chunks[shelf.used] = makeChunk(size);
    }

    ++shelf.used;
}

UniformRing::Chunk UniformRing::makeChunk(std::size_t size) {
    Chunk chunk{.size = size};
    gl.genBuffers(1, &chunk.buffer);
    state.bindBuffer(Gl::kUniformBuffer, chunk.buffer);

    const auto total = static_cast<Gl::SizeiPtr>(size);
    if (!gl.getFeatures().bufferStorage) {
        gl.bufferData(Gl::kUniformBuffer, total, nullptr, Gl::kStreamDraw);
        return chunk;
    }

    const Gl::Bitfield flags = Gl::kMapWriteBit | Gl::kMapPersistentBit | Gl::kMapCoherentBit;
    gl.bufferStorage(Gl::kUniformBuffer, total, nullptr, flags);
    chunk.memory = static_cast<std::byte*>(gl.mapBufferRange(Gl::kUniformBuffer, 0, total, flags));
    if (chunk.memory == nullptr) {
        releaseChunk(chunk);
        throw std::runtime_error("The OpenGL context could not map the buffer that carries the uniforms of the draws to the GPU.");
    }

    return chunk;
}

// Deleting the buffer unmaps it and unbinds it from every binding point of the context.
void UniformRing::releaseChunk(Chunk& chunk) noexcept {
    if (chunk.buffer == 0) {
        return;
    }

    gl.deleteBuffers(1, &chunk.buffer);
    state.forgetBuffer(chunk.buffer);
    chunk = {};
}

// The fence of the frame that wrote the region last passed before the region began again, so a mapping without synchronization overwrites nothing that the GPU still reads.
void UniformRing::copy(const Chunk& chunk, std::size_t offset, std::span<const std::byte> data) {
    if (chunk.memory != nullptr) {
        std::memcpy(chunk.memory + offset, data.data(), data.size());
        return;
    }

    const auto start = static_cast<Gl::IntPtr>(offset);
    const auto size = static_cast<Gl::SizeiPtr>(data.size());
    state.bindBuffer(Gl::kUniformBuffer, chunk.buffer);
    if (gl.isWeb()) {
        gl.bufferSubData(Gl::kUniformBuffer, start, size, data.data());
        return;
    }

    const Gl::Bitfield access = Gl::kMapWriteBit | Gl::kMapUnsynchronizedBit | Gl::kMapInvalidateRangeBit;
    void* mapped = gl.mapBufferRange(Gl::kUniformBuffer, start, size, access);
    if (mapped == nullptr) {
        throw std::runtime_error("The OpenGL context could not map the buffer that carries the uniforms of the draws to the GPU.");
    }

    std::memcpy(mapped, data.data(), data.size());
    gl.unmapBuffer(Gl::kUniformBuffer);
}

void UniformRing::trim() {
    for (Region& kept : regions) {
        for (Shelf& shelf : kept.shelves) {
            for (std::size_t index = shelf.used; index < shelf.chunks.size(); ++index) {
                releaseChunk(shelf.chunks[index]);
            }

            shelf.chunks.resize(shelf.used);
        }
    }
}

std::size_t UniformRing::getSpareBytes() const noexcept {
    std::size_t spare = 0;
    for (const Region& kept : regions) {
        for (const Shelf& shelf : kept.shelves) {
            for (std::size_t index = shelf.used; index < shelf.chunks.size(); ++index) {
                spare += shelf.chunks[index].size;
            }
        }
    }

    return spare;
}

} // namespace haylen::gpu::opengl
