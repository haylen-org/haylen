#include "graphics/Readbacks.hpp"

#include <cstddef>
#include <cstring>
#include <exception>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics {

void Readbacks::readTarget(const RenderTarget& target, TargetCallback done) {
    reads.push_back({.target = target, .done = std::move(done)});
}

void Readbacks::readBuffer(const Buffer& buffer, std::size_t offset, std::size_t size, Device::BufferReadCallback done) {
    bufferReads.push_back({.buffer = buffer, .offset = offset, .size = size, .done = std::move(done)});
}

// A read starts its copy at the first call after the frame that asked for it, and hands what it copied to the task pool once the copy finished. Failed reads reach their callbacks after the walk, since a callback may ask for another read.
void Readbacks::process(gpu::Device& gpu, core::JobSystem& jobs) {
    std::vector<std::pair<TargetCallback, std::string>> failed;
    for (std::size_t index = 0; index < reads.size();) {
        PendingRead& read = reads[index];
        const TextureResource& resource = *read.target.getTexture().getResource();
        if (!read.copy) {
            try {
                read.copy = gpu.readImage(resource.getImage(), resource.getWidth(), resource.getHeight(), getLayout(read.done));
            } catch (const std::exception& error) {
                failed.emplace_back(std::move(read.done), error.what());
                reads.erase(reads.begin() + static_cast<std::ptrdiff_t>(index));
                continue;
            }

            ++index;
            continue;
        }

        std::optional<std::vector<std::uint8_t>> copied;
        try {
            copied = read.copy->poll();
        } catch (const std::exception& error) {
            failed.emplace_back(std::move(read.done), error.what());
            reads.erase(reads.begin() + static_cast<std::ptrdiff_t>(index));
            continue;
        }

        if (!copied) {
            ++index;
            continue;
        }

        const int width = resource.getWidth();
        const int height = resource.getHeight();
        const bool flipped = resource.isFlipped();
        TargetCallback done = std::move(read.done);
        reads.erase(reads.begin() + static_cast<std::ptrdiff_t>(index));
        deliver(jobs, std::move(*copied), width, height, flipped, std::move(done));
    }

    for (auto& [done, error] : failed) {
        fail(done, error);
    }

    processBufferReads(gpu);
}

gpu::Device::ReadbackLayout Readbacks::getLayout(const TargetCallback& done) noexcept {
    return std::holds_alternative<Device::LightReadCallback>(done) ? gpu::Device::ReadbackLayout::RgbaFloat : gpu::Device::ReadbackLayout::Rgba8;
}

// Pixels become an image of straight colors, and light keeps its floats as they are, each with its top row first.
void Readbacks::deliver(core::JobSystem& jobs, std::vector<std::uint8_t> copied, int width, int height, bool flipped, TargetCallback done) {
    if (Device::ReadCallback* imageDone = std::get_if<Device::ReadCallback>(&done)) {
        // clang-format off
        jobs.run([pixels = std::move(copied), width, height, flipped]() mutable {
            return Image::fromRendered(std::move(pixels), width, height, flipped);
        }, [callback = std::move(*imageDone)](core::JobSystem::Result<Image> result) {
            callback(std::move(result.value), result.error);
        });
        // clang-format on
        return;
    }

    // clang-format off
    jobs.run([floats = std::move(copied), width, height, flipped] {
        return makeLight(floats, width, height, flipped);
    }, [callback = std::get<Device::LightReadCallback>(std::move(done))](core::JobSystem::Result<Device::TargetLight> result) {
        callback(std::move(result.value), result.error);
    });
    // clang-format on
}

Device::TargetLight Readbacks::makeLight(const std::vector<std::uint8_t>& copied, int width, int height, bool flipped) {
    const std::size_t rowValues = static_cast<std::size_t>(width) * 4;
    Device::TargetLight light{.width = width, .height = height, .values = std::vector<float>(rowValues * static_cast<std::size_t>(height))};
    for (int row = 0; row < height; ++row) {
        const int source = flipped ? height - 1 - row : row;
        std::memcpy(light.values.data() + static_cast<std::size_t>(row) * rowValues, copied.data() + static_cast<std::size_t>(source) * rowValues * sizeof(float), rowValues * sizeof(float));
    }

    return light;
}

void Readbacks::fail(TargetCallback& done, const std::string& error) {
    std::visit([&error](auto& callback) { callback(std::nullopt, error); }, done);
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
