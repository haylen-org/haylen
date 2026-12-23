#include "haylen/graphics/ContentCopy.hpp"

#include <zstd.h>

#include <stdexcept>

#include "haylen/core/JobSystem.hpp"

namespace haylen::graphics {

debug::ObjectCounter& ContentCopy::State::counter = *new debug::ObjectCounter("GpuContentCopy", debug::ObjectCounter::Kind::Native);

ContentCopy::ContentCopy(std::span<const std::span<const std::byte>> parts, core::JobSystem& jobs) : state(std::make_shared<State>()) {
    for (const std::span<const std::byte> part : parts) {
        state->plainSize += part.size();
    }

    state->bytes.reserve(state->plainSize);
    for (const std::span<const std::byte> part : parts) {
        state->bytes.insert(state->bytes.end(), part.begin(), part.end());
    }

    state->tracked.setBytes(state->plainSize);
    if (state->plainSize >= kSmallestCompressed) {
        jobs.schedule([shared = state] { shared->compress(); });
    }
}

// Only this job changes the bytes, so it reads them without the lock while others may read them too. Bytes that do not shrink, such as those of a noise, stay as they are.
void ContentCopy::State::compress() {
    std::vector<std::byte> packed(ZSTD_compressBound(bytes.size()));
    const std::size_t size = ZSTD_compress(packed.data(), packed.size(), bytes.data(), bytes.size(), kLevel);
    if (ZSTD_isError(size) != 0U) {
        throw std::runtime_error("Haylen could not compress the content that it keeps of a texture or a buffer.");
    }

    if (size >= bytes.size()) {
        return;
    }

    packed.resize(size);
    packed.shrink_to_fit();
    const std::scoped_lock lock(mutex);
    bytes = std::move(packed);
    compressed = true;
    tracked.setBytes(size);
}

std::vector<std::byte> ContentCopy::read() const {
    const std::scoped_lock lock(state->mutex);
    if (!state->compressed) {
        return state->bytes;
    }

    std::vector<std::byte> plain(state->plainSize);
    const std::size_t size = ZSTD_decompress(plain.data(), plain.size(), state->bytes.data(), state->bytes.size());
    if (ZSTD_isError(size) != 0U || size != plain.size()) {
        throw std::runtime_error("Haylen could not read the content that it kept of a texture or a buffer.");
    }

    return plain;
}

} // namespace haylen::graphics
