#pragma once

#include <webgpu/webgpu.h>

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "gpu/MappedReadback.hpp"

namespace haylen::gpu::webgpu {

// A buffer that the CPU maps once the GPU finished the copy into it, without waiting for it, which the readbacks of images and buffers copy into. A buffer that is destroyed ends its mapping before the call returns, so the callback of the mapping never outlives the buffer, and a lost device ends the mapping as failed.
class Staging final : public MappedReadback::Staging {
  public:
    // Makes the buffer of the size, whose rows lie `pitch` bytes apart.
    Staging(WGPUDevice device, std::uint64_t bytes, std::size_t pitch, std::string_view label);
    ~Staging() override;

    [[nodiscard]] WGPUBuffer getBuffer() const noexcept;

    // Submits the commands of the encoder that copy into the buffer on their own and starts mapping the buffer, which is ready once the GPU finished them.
    void submit(WGPUQueue queue, WGPUCommandEncoder encoder);

    [[nodiscard]] Status map(MappedReadback::Mapping& mapping) override;
    void unmap() noexcept override;

  private:
    // Where the mapping stands, which its callback sets.
    enum class State : std::uint8_t {
        Mapping,
        Mapped,
        Failed,
    };

    static void receiveMapping(WGPUMapAsyncStatus status, WGPUStringView message, void* first, void* second);

    WGPUBuffer buffer = nullptr;
    std::uint64_t size;
    std::size_t rowPitch;
    State state = State::Mapping;
};

} // namespace haylen::gpu::webgpu
