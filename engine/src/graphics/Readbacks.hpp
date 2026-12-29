#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "haylen/core/Failure.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/RenderTarget.hpp"

namespace haylen::core {
class FailureList;
class JobSystem;
} // namespace haylen::core

namespace haylen::graphics {

// The pixels and the light of render targets and the bytes of buffers that callers asked for, which copy once the frame that asked was submitted and reach their callbacks on the frame thread in a later frame.
class Readbacks final {
  public:
    // What receives the read of a target: its pixels as an image or its light as floats.
    using TargetCallback = std::variant<Device::ReadCallback, Device::LightReadCallback>;

    // What the pixels of a target hold: colors multiplied by their alpha, as a canvas leaves them, colors as they are, or the bits of a float in the four bytes of each pixel, one color of the target for each channel of the light.
    enum class Pixels : std::uint8_t {
        Rendered,
        Straight,
        FloatBits,
    };

    void readTarget(const RenderTarget& target, TargetCallback done, Pixels pixels = Pixels::Rendered);
    void readBuffer(const Buffer& buffer, std::size_t offset, std::size_t size, Device::BufferReadCallback done);

    // Copies the small ranges that the frame asked for into one buffer, as the last commands of the frame, so all of them reach the CPU through one read.
    void gather(Device& device);

    // Starts the copies of the reads that the last frame asked for and hands over the finished ones through the task pool, which turns pixels into straight colors with the top row first and puts the top row of light first.
    void process(gpu::Device& gpu, core::JobSystem& jobs);

    // Hands a failure to the callback of a read.
    static void fail(const TargetCallback& done, core::Failure failure);

    // Hands the reason to the callback of every read that has not finished, whose copies went with the device, and adds what the callbacks fail with.
    void failAll(const std::string& reason, core::FailureList& failures);

    // Drops every read that has not reached its callback, which never runs.
    void cancel() noexcept;

    [[nodiscard]] std::size_t getPendingCount() const noexcept;

  private:
    static constexpr std::size_t kChannels = 4;

    // A range of more bytes copies alone, since its second copy would cost more than a read of its own.
    static constexpr std::size_t kMostGathered = 4096;

    // The copy of one color of a target, and its bytes once the GPU finished it.
    struct ColorCopy {
        std::unique_ptr<gpu::Device::Readback> copy{};
        std::optional<std::vector<std::uint8_t>> bytes{};
    };

    // A target copies its first color, or the four that hold the bits of its light.
    struct PendingRead {
        RenderTarget target;
        TargetCallback done;
        Pixels pixels = Pixels::Rendered;
        bool started = false;
        std::array<ColorCopy, kChannels> copies{};
    };

    // The bytes that a callback asked for, within the range that its read copies.
    struct BufferPart {
        std::size_t offset = 0;
        std::size_t size = 0;
        Device::BufferReadCallback done;
    };

    struct PendingBufferRead {
        Buffer buffer;
        std::size_t offset = 0;
        std::size_t size = 0;
        std::vector<BufferPart> parts{};
        std::unique_ptr<gpu::Device::Readback> copy{};
    };

    // WebGL2 copies the bytes of an index buffer into no other kind of buffer.
    [[nodiscard]] static bool isGathered(const PendingBufferRead& read) noexcept;
    void processBufferReads(gpu::Device& gpu, core::FailureList& failures);

    // Starts the copies of a read, or takes the ones that finished, and tells whether it has every one.
    [[nodiscard]] static bool advance(gpu::Device& gpu, PendingRead& read);
    [[nodiscard]] static std::size_t countCopies(const PendingRead& read) noexcept;
    [[nodiscard]] static gpu::Device::ReadbackLayout getLayout(const PendingRead& read) noexcept;
    static void deliver(core::JobSystem& jobs, PendingRead read);
    [[nodiscard]] static Device::TargetLight makeLight(const std::array<std::vector<std::uint8_t>, kChannels>& colors, int width, int height, Pixels pixels);

    std::vector<PendingRead> reads;
    std::vector<PendingBufferRead> bufferReads;
    Buffer gathered;
};

} // namespace haylen::graphics
