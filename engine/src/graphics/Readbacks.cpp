#include "graphics/Readbacks.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "haylen/core/FailureList.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics {

void Readbacks::readTarget(const RenderTarget& target, TargetCallback done, Pixels pixels) {
    reads.push_back({.target = target, .done = std::move(done), .pixels = pixels});
}

void Readbacks::readBuffer(const Buffer& buffer, std::size_t offset, std::size_t size, Device::BufferReadCallback done) {
    PendingBufferRead& read = bufferReads.emplace_back(PendingBufferRead{.buffer = buffer, .offset = offset, .size = size});
    read.parts.push_back({.size = size, .done = std::move(done)});
}

bool Readbacks::isGathered(const PendingBufferRead& read) noexcept {
    return !read.copy && read.size <= kMostGathered && !read.buffer.getUsage().index;
}

// The read of the buffer follows the frame at once, so one buffer serves every frame and grows to twice its size, and the reads of a frame whose buffer still waits for that copy stay apart.
void Readbacks::gather(Device& device) {
    const bool waits = std::ranges::any_of(bufferReads, [this](const PendingBufferRead& read) { return !read.copy && read.buffer == gathered; });
    if (waits) {
        return;
    }

    std::size_t bytes = 0;
    std::size_t count = 0;
    for (const PendingBufferRead& read : bufferReads) {
        if (isGathered(read)) {
            bytes += read.size;
            ++count;
        }
    }

    if (count < 2) {
        return;
    }

    if (!gathered.isValid() || gathered.getSize() < bytes) {
        const std::size_t doubled = gathered.isValid() ? gathered.getSize() * 2 : 0;
        gathered = device.createBuffer(std::max(bytes, doubled), {.usage = {.copySource = true, .copyDestination = true}, .update = Buffer::Update::Dynamic, .label = "haylen-gathered-reads", .announcesLoss = false});
    }

    PendingBufferRead joined{.buffer = gathered, .size = bytes};
    std::size_t place = 0;
    for (PendingBufferRead& read : bufferReads) {
        if (!isGathered(read)) {
            continue;
        }

        device.copyBuffer(read.buffer, read.offset, gathered, place, read.size);
        for (BufferPart& part : read.parts) {
            joined.parts.push_back({.offset = place + part.offset, .size = part.size, .done = std::move(part.done)});
        }

        place += read.size;
    }

    std::erase_if(bufferReads, isGathered);
    bufferReads.push_back(std::move(joined));
}

std::size_t Readbacks::getPendingCount() const noexcept {
    std::size_t count = reads.size();
    for (const PendingBufferRead& read : bufferReads) {
        count += read.parts.size();
    }

    return count;
}

// A read starts its copies at the first call after the frame that asked for it, and hands what it copied to the task pool once every copy finished. Failed reads reach their callbacks after the walk, since a callback may ask for another read, and a callback that fails keeps no other from its answer.
void Readbacks::process(gpu::Device& gpu, core::JobSystem& jobs) {
    std::vector<std::pair<TargetCallback, core::Failure>> failed;
    for (std::size_t index = 0; index < reads.size();) {
        PendingRead& read = reads[index];
        bool copied = false;
        try {
            copied = advance(gpu, read);
        } catch (const std::exception& error) {
            failed.emplace_back(std::move(read.done), core::Failure::from(error));
            reads.erase(reads.begin() + static_cast<std::ptrdiff_t>(index));
            continue;
        }

        if (!copied) {
            ++index;
            continue;
        }

        PendingRead finished = std::move(read);
        reads.erase(reads.begin() + static_cast<std::ptrdiff_t>(index));
        deliver(jobs, std::move(finished));
    }

    core::FailureList failures;
    for (auto& [done, failure] : failed) {
        failures.attempt([&done, &failure] { fail(done, std::move(failure)); });
    }

    processBufferReads(gpu, failures);
    failures.raise();
}

bool Readbacks::advance(gpu::Device& gpu, PendingRead& read) {
    const std::span<ColorCopy> copies = std::span(read.copies).first(countCopies(read));
    if (!read.started) {
        for (std::size_t index = 0; index < copies.size(); ++index) {
            const TextureResource& color = *read.target.getTexture(index).getResource();
            copies[index].copy = gpu.readImage(color.getImage(), color.getWidth(), color.getHeight(), getLayout(read));
        }

        read.started = true;
        return false;
    }

    bool finished = true;
    for (ColorCopy& color : copies) {
        if (!color.bytes) {
            color.bytes = color.copy->poll();
        }

        finished = finished && color.bytes.has_value();
    }

    return finished;
}

std::size_t Readbacks::countCopies(const PendingRead& read) noexcept {
    return read.pixels == Pixels::FloatBits ? kChannels : 1;
}

gpu::Device::ReadbackLayout Readbacks::getLayout(const PendingRead& read) noexcept {
    const bool floats = read.pixels != Pixels::FloatBits && std::holds_alternative<Device::LightReadCallback>(read.done);
    return floats ? gpu::Device::ReadbackLayout::RgbaFloat : gpu::Device::ReadbackLayout::Rgba8;
}

// Pixels become an image of straight colors, and light keeps its floats as they are, each with its top row first. The workers take the bytes alone, since a copy is an object of the device, which ends on the frame thread.
void Readbacks::deliver(core::JobSystem& jobs, PendingRead read) {
    const int width = read.target.getWidth();
    const int height = read.target.getHeight();
    if (Device::ReadCallback* imageDone = std::get_if<Device::ReadCallback>(&read.done)) {
        // clang-format off
        jobs.run([copied = std::move(*read.copies.front().bytes), width, height, pixels = read.pixels]() mutable {
            return pixels == Pixels::Rendered ? Image::fromRendered(std::move(copied), width, height) : Image(width, height, std::move(copied));
        }, std::move(*imageDone));
        // clang-format on
        return;
    }

    std::array<std::vector<std::uint8_t>, kChannels> colors;
    for (std::size_t channel = 0; channel < countCopies(read); ++channel) {
        colors[channel] = std::move(*read.copies[channel].bytes);
    }

    // clang-format off
    jobs.run([colors = std::move(colors), width, height, pixels = read.pixels] {
        return makeLight(colors, width, height, pixels);
    }, std::get<Device::LightReadCallback>(std::move(read.done)));
    // clang-format on
}

// The bits of a float come from its lowest byte, whatever the byte order of the machine.
Device::TargetLight Readbacks::makeLight(const std::array<std::vector<std::uint8_t>, kChannels>& colors, int width, int height, Pixels pixels) {
    const std::size_t count = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    Device::TargetLight light{.width = width, .height = height, .values = std::vector<float>(count * kChannels)};
    if (pixels != Pixels::FloatBits) {
        std::memcpy(light.values.data(), colors.front().data(), light.values.size() * sizeof(float));
        return light;
    }

    for (std::size_t channel = 0; channel < kChannels; ++channel) {
        const std::vector<std::uint8_t>& bytes = colors[channel];
        for (std::size_t pixel = 0; pixel < count; ++pixel) {
            const std::uint8_t* const lowest = bytes.data() + pixel * sizeof(std::uint32_t);
            const std::uint32_t bits = std::uint32_t{lowest[0]} | (std::uint32_t{lowest[1]} << 8U) | (std::uint32_t{lowest[2]} << 16U) | (std::uint32_t{lowest[3]} << 24U);
            light.values[pixel * kChannels + channel] = std::bit_cast<float>(bits);
        }
    }

    return light;
}

void Readbacks::fail(const TargetCallback& done, core::Failure failure) {
    std::visit([&failure](const auto& callback) { callback(std::move(failure)); }, done);
}

// A callback may ask for another read, which waits for the next device.
void Readbacks::failAll(const std::string& reason, core::FailureList& failures) {
    for (PendingRead& read : std::exchange(reads, {})) {
        failures.attempt([&read, &reason] { fail(read.done, {.message = reason}); });
    }

    for (PendingBufferRead& read : std::exchange(bufferReads, {})) {
        for (BufferPart& part : read.parts) {
            failures.attempt([&part, &reason] { part.done(core::Failure{.message = reason}); });
        }
    }
}

void Readbacks::cancel() noexcept {
    reads.clear();
    bufferReads.clear();
    gathered = {};
}

// A read starts its copy at the first call after the frame that asked for it, and hands each part its bytes once the copy finished. Callbacks run after the walk, since a callback may ask for another read.
void Readbacks::processBufferReads(gpu::Device& gpu, core::FailureList& failures) {
    std::vector<std::pair<std::vector<BufferPart>, std::vector<std::uint8_t>>> finished;
    std::vector<std::pair<std::vector<BufferPart>, core::Failure>> failed;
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
            failed.emplace_back(std::move(read.parts), core::Failure::from(error));
            bufferReads.erase(bufferReads.begin() + static_cast<std::ptrdiff_t>(index));
            continue;
        }

        if (!bytes) {
            ++index;
            continue;
        }

        finished.emplace_back(std::move(read.parts), std::move(*bytes));
        bufferReads.erase(bufferReads.begin() + static_cast<std::ptrdiff_t>(index));
    }

    for (auto& [parts, bytes] : finished) {
        for (BufferPart& part : parts) {
            const auto first = bytes.begin() + static_cast<std::ptrdiff_t>(part.offset);
            std::vector<std::uint8_t> own = part.size == bytes.size() ? std::move(bytes) : std::vector<std::uint8_t>(first, first + static_cast<std::ptrdiff_t>(part.size));
            failures.attempt([&part, &own] { part.done(std::move(own)); });
        }
    }

    for (auto& [parts, failure] : failed) {
        for (BufferPart& part : parts) {
            failures.attempt([&part, &failure] { part.done(failure); });
        }
    }
}

} // namespace haylen::graphics
