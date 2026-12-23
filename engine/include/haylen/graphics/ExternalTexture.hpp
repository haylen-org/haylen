#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <vector>

#include "haylen/core/Signal.hpp"
#include "haylen/gpu/Api.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics {

class Device;

// A texture that a producer outside the renderer fills while the app runs, such as a video, a native stream of a plugin or the camera of XR. The producer pushes its newest frame from any thread, as pixels or as a buffer of the platform on the GPU, the texture keeps only the newest one, and the external textures of the engine upload the pixels, or convert the buffer on the GPU without a copy of its pixels on the CPU, at the start of a frame when it is new, so the texture changes once per frame at most. A frame of another size resizes the texture in place, so every handle to it stays current. Everything but `push` and `hasNewFrame` runs on the frame thread.
class ExternalTexture final {
  public:
    // A picture as RGBA8 rows without padding, with its time in seconds.
    struct Frame {
        std::vector<std::uint8_t> pixels;
        int width = 0;
        int height = 0;
        double timestamp = 0.0;
    };

    // A frame of a buffer of the platform on the GPU with its time in seconds, which the GPU converts into the image of the texture without a copy of its pixels on the CPU.
    struct BufferFrame {
        gpu::Device::ExternalFrame frame{};
        double timestamp = 0.0;
    };

    // A texture opened with a size of 0 by 0 takes the size of its first frame. Throws `std::invalid_argument` for a negative size.
    ExternalTexture(int width, int height);

    // Shows its frames in a dynamic flat texture that the owner made, in place of one of its own, which keeps its sampling, its mipmaps and what it holds until the first frame. Throws `std::invalid_argument` for a texture that is no flat dynamic one.
    explicit ExternalTexture(Texture target);

    ExternalTexture(const ExternalTexture&) = delete;
    ExternalTexture& operator=(const ExternalTexture&) = delete;

    // Runs the release of a buffer that no update received.
    ~ExternalTexture();

    // Takes the frame from any thread and hands back in `frame` the storage of an older one, so a producer that fills the frame it got back allocates nothing once the sizes settle. A newer frame replaces one that the app has not received yet. Throws `std::invalid_argument` for a size that is not positive or pixels that do not fill it.
    void push(Frame& frame);

    // Takes the frame of a buffer from any thread. A newer frame replaces one that the app has not received yet, whose release runs on the thread of the push. Throws `std::invalid_argument` for a size that is not positive, or once an engine drew the texture, for a kind of buffer or a format that its graphics API does not import, whose message names the kind or the format and the API, and runs the release of the frame before it throws.
    void push(BufferFrame&& frame);

    // Whether the graphics API of the last engine that drew the texture imports frames of the kind and the format, from any thread, which is `false` until an engine drew it, so a producer that can hand over pixels instead, such as a web page, picks the buffer only where it shows.
    [[nodiscard]] bool importsFrames(gpu::FrameKind kind, gpu::FrameFormat format) const noexcept;

    // Whether a frame arrived that the next update uploads.
    [[nodiscard]] bool hasNewFrame();

    // Uploads the newest frame into the texture, or shows its buffer, when it is new, emits `frameReceived` and returns `true`, and returns `false` when no frame arrived since the last update. Throws `std::invalid_argument` for a buffer that the graphics API of the device does not import, as `Device::replaceTexture` does.
    bool update(Device& device);

    // Returns the texture, created on the device the first time. Until the first frame it holds transparent pixels of the size the texture opened with, or a single one.
    [[nodiscard]] const Texture& getTexture(Device& device);

    // The size of the frame the texture shows, or the size the texture opened with before the first frame.
    [[nodiscard]] int getWidth() const noexcept {
        return shown.width;
    }
    [[nodiscard]] int getHeight() const noexcept {
        return shown.height;
    }

    // How many frames the app received, which leaves out the frames that newer ones replaced before an update.
    [[nodiscard]] std::uint64_t getFrameCount() const noexcept {
        return frameCount;
    }

    // How many of the frames that the app received came as pixels, which the texture copied, while the others came in buffers of the platform that the GPU converted without a copy on the CPU.
    [[nodiscard]] std::uint64_t getCopiedFrameCount() const noexcept {
        return copiedFrameCount;
    }
    [[nodiscard]] double getTimestamp() const noexcept {
        return shown.timestamp;
    }

    // Uploads the pixels that the texture shows again, for a GPU device that replaced a lost one. A frame of a buffer of the platform lived on the lost device alone, so the texture stays empty until the next frame of its producer.
    void refill(Device& device);

    // Lets go of the texture and the listeners when the engine that draws it stops. The newest frame stays for the next engine.
    void detach();

    // Receives the timestamp of every frame the app receives.
    core::Signal<double> frameReceived;

  private:
    // Pictures look best filtered, so the texture samples linearly.
    static const Texture::Options kTextureOptions;

    // What waits for the next update: nothing, the pixels of `latest` or the buffer of `latestBuffer`.
    enum class Arrival : std::uint8_t {
        None,
        Pixels,
        Buffer,
    };

    // The bit of `imports` that tells that an engine drew the texture, after which the bits of the kinds of buffers that its graphics API imports, and above them the bits of the formats, are known.
    static constexpr std::uint32_t kImportsKnown = 0x10000;
    static constexpr unsigned kFormatShift = 8;

    void createTexture(Device& device);
    void learnImports(Device& device);
    void showBuffer(Device& device, BufferFrame&& arriving);
    static void release(gpu::Device::ExternalFrame& frame) noexcept;

    std::mutex mutex;
    Frame latest;
    BufferFrame latestBuffer;
    Arrival fresh = Arrival::None;

    // The kinds of buffers and the formats that the graphics API of the last engine that drew the texture imports, with `kImportsKnown`, and that API, which a push of a buffer reads on its own thread.
    std::atomic<std::uint32_t> imports = 0;
    std::atomic<gpu::Api> api = gpu::Api::None;

    Frame shown;
    Texture texture;
    std::uint64_t frameCount = 0;
    std::uint64_t copiedFrameCount = 0;
};

} // namespace haylen::graphics
