#pragma once

#include <cstdint>
#include <string>

namespace haylen::platform::web {

// The streams of the web parts of plugins, which a page opens and pushes frames into. Opening answers the address of the stream, which stays valid for good, or 0 when it fails. A video stream takes RGBA8 frames without padding, or the `VideoFrame`s that the engine side of the page keeps by id, which the graphics device samples without reading their pixels, and an audio stream interleaved float frames. The calls that fail keep their error for `getLastError` as the JSON `{code, message}`.
class Streams final {
  public:
    [[nodiscard]] void* openVideoStream(const char* plugin, const char* name);
    int pushVideoFrame(void* stream, const std::uint8_t* pixels, int width, int height, double timestamp);

    // Hands the stream the `VideoFrame` of the id, which the engine side closes once the graphics device no longer needs it, or at once when the push fails.
    int pushGpuVideoFrame(void* stream, std::uint32_t frame, int width, int height, double timestamp);

    // Whether the graphics API of the engine that drew the stream last samples `VideoFrame`s, so the page hands them over instead of their pixels.
    [[nodiscard]] static int takesVideoFrames(void* stream) noexcept;

    [[nodiscard]] void* openAudioStream(const char* plugin, const char* name, int sampleRate, int channels, int capacityFrames);
    int pushAudioFrames(void* stream, const float* samples, int frames);

    // The frames that the ring of an audio stream has room for, which the page of the Worker mode keeps its pushes within.
    [[nodiscard]] static int getAudioStreamRoom(void* stream) noexcept;

    [[nodiscard]] const char* getLastError() const noexcept;

  private:
    static void closeVideoFrame(std::uint32_t frame) noexcept;

    std::string lastError;
};

} // namespace haylen::platform::web
