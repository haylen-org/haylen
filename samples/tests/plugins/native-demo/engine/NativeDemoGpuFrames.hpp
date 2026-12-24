#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

#include <haylen/contract/HaylenContract.h>
#include <haylen/contract/c/HaylenPlatform.h>

namespace native_demo_plugin {

// The buffers of the platform that the video of the desktops fills with the pixels of the picture and pushes without a copy where the graphics API of the app samples them: shared textures of Direct3D 11 with a shared fence on Windows, linear DMA-BUFs of GBM on Linux and pixel buffers over IOSurfaces on macOS, made on the GPU that the native handles of the app name. A buffer takes a new frame only once the engine let go of it, and the buffers live until the engine let go of the last one.
class NativeDemoGpuFrames final {
  public:
    static constexpr std::size_t kBuffers = 3;

    // Makes the buffers of `width` by `height` pixels on the GPU that `adapter` of the native handles of the app names. Throws `std::runtime_error` with the reason when the system makes none.
    NativeDemoGpuFrames(std::uint64_t adapter, std::uint32_t width, std::uint32_t height);

    // The kind of the buffers, as `HaylenGpuFrameKind` names it, whose pixels are BGRA8.
    [[nodiscard]] std::uint32_t getKind() const noexcept;

    // Fills a free buffer with rows of BGRA8 pixels without padding and pushes it into the stream, and returns `false` while the engine holds every buffer. Throws `std::runtime_error` with the sentence of the engine when the stream refuses the frame.
    bool push(HaylenObject stream, std::span<const std::uint8_t> pixels, double timestamp);

  private:
    // The buffers as the system of the file keeps them.
    struct Native;

    // The buffers with the ones that the engine holds, which the callback of every pushed frame shares.
    struct Pool {
        std::shared_ptr<Native> native;
        std::array<std::atomic<bool>, kBuffers> held{};
    };

    // What the callback of a frame keeps: the pool and the buffer that the engine holds.
    struct Hold {
        std::shared_ptr<Pool> pool;
        std::size_t index = 0;
    };

    // Makes the buffers as the system of the file does it, and writes the pixels into buffer `index` and describes it in the frame.
    [[nodiscard]] static std::shared_ptr<Native> open(std::uint64_t adapter, std::uint32_t width, std::uint32_t height);
    static void fill(Native& native, std::size_t index, std::span<const std::uint8_t> pixels, HaylenGpuPlatformFrame& frame);

    static HaylenResult released(void* user, const HaylenStruct* arguments, HaylenError* error);
    static void forget(void* user);

    std::shared_ptr<Pool> pool;
};

} // namespace native_demo_plugin
