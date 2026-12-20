#pragma once

#include <cstdint>
#include <mutex>
#include <vector>

#include "haylen/core/Signal.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics {

class Device;

// A texture that a producer outside the renderer fills while the app runs, such as a video, a native stream of a plugin or the camera of XR. The producer pushes its newest frame from any thread, the texture keeps only the newest one, and the external textures of the engine upload it at the start of a frame when it is new, so the texture changes once per frame at most. A frame of another size resizes the texture in place, so every handle to it stays current. Everything but `push` and `hasNewFrame` runs on the frame thread.
class ExternalTexture final {
  public:
    // A picture as RGBA8 rows without padding, with its time in seconds.
    struct Frame {
        std::vector<std::uint8_t> pixels;
        int width = 0;
        int height = 0;
        double timestamp = 0.0;
    };

    // A texture opened with a size of 0 by 0 takes the size of its first frame. Throws `std::invalid_argument` for a negative size.
    ExternalTexture(int width, int height);

    ExternalTexture(const ExternalTexture&) = delete;
    ExternalTexture& operator=(const ExternalTexture&) = delete;

    // Takes the frame from any thread and hands back in `frame` the storage of an older one, so a producer that fills the frame it got back allocates nothing once the sizes settle. A newer frame replaces one that the app has not received yet. Throws `std::invalid_argument` for a size that is not positive or pixels that do not fill it.
    void push(Frame& frame);

    // Whether a frame arrived that the next update uploads.
    [[nodiscard]] bool hasNewFrame();

    // Uploads the newest frame into the texture when it is new, emits `frameReceived` and returns `true`, and returns `false` when no frame arrived since the last update.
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
    [[nodiscard]] double getTimestamp() const noexcept {
        return shown.timestamp;
    }

    // Lets go of the texture and the listeners when the engine that draws it stops. The newest frame stays for the next engine.
    void detach();

    // Receives the timestamp of every frame the app receives.
    core::Signal<double> frameReceived;

  private:
    // Pictures look best filtered, so the texture samples linearly.
    static const Texture::Options kTextureOptions;

    void createTexture(Device& device);

    std::mutex mutex;
    Frame latest;
    bool fresh = false;

    Frame shown;
    Texture texture;
    std::uint64_t frameCount = 0;
};

} // namespace haylen::graphics
