#pragma once

#include <cstdint>
#include <string>

namespace haylen::platform::web {

// The streams of the web parts of plugins, which a page opens and pushes frames into. Opening answers the address of the stream, which stays valid for good, or 0 when it fails. A video stream takes RGBA8 frames without padding and an audio stream interleaved float frames. The calls that fail keep their error for `getLastError` as the JSON `{code, message}`.
class Streams final {
  public:
    [[nodiscard]] void* openVideoStream(const char* plugin, const char* name);
    int pushVideoFrame(void* stream, const std::uint8_t* pixels, int width, int height, double timestamp);
    [[nodiscard]] void* openAudioStream(const char* plugin, const char* name, int sampleRate, int channels, int capacityFrames);
    int pushAudioFrames(void* stream, const float* samples, int frames);

    // The frames that the ring of an audio stream has room for, which the page of the Worker mode keeps its pushes within.
    [[nodiscard]] static int getAudioStreamRoom(void* stream) noexcept;

    [[nodiscard]] const char* getLastError() const noexcept;

  private:
    std::string lastError;
};

} // namespace haylen::platform::web
