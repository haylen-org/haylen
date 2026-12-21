#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "haylen/platform/native/HaylenNative.h"

namespace haylen::platform {

// The functions of the `HaylenNativeApi` that native libraries receive. A library calls them from any thread and without a context, so each one reaches the native API, the streams and the relays of the process through the process, and runs through the guard of the entries from other languages, so one that fails logs why instead of throwing into C.
class NativeEntries final {
  public:
    static const HaylenNativeApi kTable;

  private:
    static void emit(const char* event, const char* payloadJson, const HaylenNativeBuffer* buffers, std::size_t bufferCount, int flags);
    static void resolve(std::uint64_t call, int ok, const char* resultJson, const HaylenNativeBuffer* buffers, std::size_t bufferCount);
    static void registerHandler(const char* method, HaylenNativeHandler handler, HaylenNativeCancel canceller, void* user);
    static void log(int level, const char* text);
    static void registerPlugin(const char* id);
    static void registerErrorHandler(HaylenNativeErrorHandler handler, void* user);
    static HaylenNativeVideoStream* openVideoStream(const char* plugin, const char* name, int format, int width, int height);
    static void pushVideoFrame(HaylenNativeVideoStream* stream, const void* pixels, int width, int height, int stride, double timestamp);
    static HaylenNativeAudioStream* openAudioStream(const char* plugin, const char* name, int sampleRate, int channels, int format, int capacityFrames);
    static std::size_t pushAudioFrames(HaylenNativeAudioStream* stream, const void* samples, std::size_t frames);
    static void registerScreen(const char* plugin, const char* name, HaylenNativeScreenOpener open, HaylenNativeScreenCancel canceller, void* user);
    static void finishScreen(std::uint64_t screen, int ok, const char* resultJson, const HaylenNativeBuffer* buffers, std::size_t bufferCount);
    static int getWindow(HaylenNativeWindow* target);
    static void coverApp();
    static void uncoverApp();

    // Copies the buffers that a library hands over, which may be null when there are none.
    [[nodiscard]] static std::vector<std::vector<std::byte>> copyBuffers(const HaylenNativeBuffer* buffers, std::size_t count);

    // A null text of a library is empty.
    [[nodiscard]] static const char* orEmpty(const char* text) noexcept;
};

} // namespace haylen::platform
