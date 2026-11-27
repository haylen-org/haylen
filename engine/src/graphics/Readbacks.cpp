#include "graphics/Readbacks.hpp"

#include <cstddef>
#include <exception>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics {

void Readbacks::readTarget(const RenderTarget& target, Device::ReadCallback done) {
    reads.push_back({.target = target, .done = std::move(done)});
}

void Readbacks::readBuffer(const Buffer& buffer, std::size_t offset, std::size_t size, Device::BufferReadCallback done) {
    bufferReads.push_back({.buffer = buffer, .offset = offset, .size = size, .done = std::move(done)});
}

// A read starts its copy at the first call after the frame that asked for it, and hands its pixels to the task pool once the copy finished. Failed reads reach their callbacks after the walk, since a callback may ask for another read.
void Readbacks::process(gpu::Device& gpu, core::JobSystem& jobs) {
    std::vector<std::pair<Device::ReadCallback, std::string>> failed;
    for (std::size_t index = 0; index < reads.size();) {
        PendingRead& read = reads[index];
        const TextureResource& resource = *read.target.getTexture().getResource();
        if (!read.copy) {
            try {
                read.copy = gpu.readImage(resource.getImage(), resource.getWidth(), resource.getHeight());
            } catch (const std::exception& error) {
                failed.emplace_back(std::move(read.done), error.what());
                reads.erase(reads.begin() + static_cast<std::ptrdiff_t>(index));
                continue;
            }

            ++index;
            continue;
        }

        std::optional<std::vector<std::uint8_t>> pixels;
        try {
            pixels = read.copy->poll();
        } catch (const std::exception& error) {
            failed.emplace_back(std::move(read.done), error.what());
            reads.erase(reads.begin() + static_cast<std::ptrdiff_t>(index));
            continue;
        }

        if (!pixels) {
            ++index;
            continue;
        }

        const int width = resource.getWidth();
        const int height = resource.getHeight();
        const bool flipped = resource.isFlipped();
        Device::ReadCallback done = std::move(read.done);
        reads.erase(reads.begin() + static_cast<std::ptrdiff_t>(index));
        // clang-format off
        jobs.run([copied = std::move(*pixels), width, height, flipped]() mutable {
            return Image::fromRendered(std::move(copied), width, height, flipped);
        }, [done = std::move(done)](core::JobSystem::Result<Image> result) {
            done(std::move(result.value), result.error);
        });
        // clang-format on
    }

    for (auto& [done, error] : failed) {
        done(std::nullopt, error);
    }

    processBufferReads(gpu);
}

void Readbacks::cancel() noexcept {
    reads.clear();
    bufferReads.clear();
}

// A read starts its copy at the first call after the frame that asked for it, and hands over its bytes once the copy finished. Callbacks run after the walk, since a callback may ask for another read.
void Readbacks::processBufferReads(gpu::Device& gpu) {
    std::vector<std::pair<Device::BufferReadCallback, std::optional<std::vector<std::uint8_t>>>> finished;
    std::vector<std::pair<Device::BufferReadCallback, std::string>> failed;
    for (std::size_t index = 0; index < bufferReads.size();) {
        PendingBufferRead& read = bufferReads[index];
        std::optional<std::vector<std::uint8_t>> bytes;
        try {
            if (!read.copy) {
                read.copy = gpu.readBuffer(read.buffer.getGpuBuffer(), read.offset, read.size);
            } else {
                bytes = read.copy->poll();
            }
        } catch (const std::exception& error) {
            failed.emplace_back(std::move(read.done), error.what());
            bufferReads.erase(bufferReads.begin() + static_cast<std::ptrdiff_t>(index));
            continue;
        }

        if (!bytes) {
            ++index;
            continue;
        }

        finished.emplace_back(std::move(read.done), std::move(bytes));
        bufferReads.erase(bufferReads.begin() + static_cast<std::ptrdiff_t>(index));
    }

    for (auto& [done, bytes] : finished) {
        done(std::move(bytes), {});
    }

    for (auto& [done, error] : failed) {
        done(std::nullopt, error);
    }
}

} // namespace haylen::graphics
