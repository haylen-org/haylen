#pragma once

#include <webgpu/webgpu.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>

namespace haylen::gpu::webgpu {

// A buffer that the CPU maps once the GPU finished the copy into it, without waiting for it, which the readbacks of images and buffers copy into. The WebGPU bindings of the browser forget what they keep for a mapping by the address of its buffer only when the browser settles the mapping, after a destroy has already freed that address for a later buffer, so a readback that goes before its mapping ended never destroys its buffer: the mapping keeps it and destroys it once it ends. A lost device ends the mapping as failed.
class ReadbackBuffer final {
  public:
    ReadbackBuffer(WGPUDevice device, std::uint64_t bytes, std::string_view label);
    ReadbackBuffer(const ReadbackBuffer&) = delete;
    ReadbackBuffer& operator=(const ReadbackBuffer&) = delete;
    ~ReadbackBuffer();

    [[nodiscard]] WGPUBuffer getBuffer() const noexcept;

    // Submits the commands of the encoder that copy into the buffer on their own and starts mapping the buffer, which is ready once the GPU finished them.
    void submit(WGPUQueue queue, WGPUCommandEncoder encoder);

    // The bytes of the buffer from the moment it is mapped until `deliver`, and none while the GPU works on the copy or after the bytes were handed over. Throws `std::runtime_error` with the sentence of the failure when the mapping failed.
    [[nodiscard]] std::optional<std::span<const std::byte>> getMapped(std::string_view failure) const;

    // Unmaps the buffer once its bytes were handed over.
    void deliver() noexcept;

  private:
    // Where the mapping stands, which its callback sets, and whether the bytes were handed over.
    enum class State : std::uint8_t {
        Mapping,
        Mapped,
        Failed,
        Delivered,
    };

    // The buffer and where its mapping stands, which the readback and the callback of the mapping share, and whether the readback went before the mapping ended, which leaves the buffer to the callback.
    struct BufferState {
        WGPUBuffer buffer = nullptr;
        State state = State::Mapping;
        bool abandoned = false;
    };

    static void receiveMapping(WGPUMapAsyncStatus status, WGPUStringView message, void* first, void* second);
    static void destroy(WGPUBuffer buffer) noexcept;

    std::uint64_t size;
    std::shared_ptr<BufferState> mapping = std::make_shared<BufferState>();
};

} // namespace haylen::gpu::webgpu
