#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string_view>

namespace haylen::platform::linux {

// GStreamer 1, the media framework of the desktop with the hardware decoding of VA-API where the system has it, which the engine loads at run time with its library of app elements, so apps also run on systems without it. It starts once for the process and stays loaded, since GStreamer keeps its registry and its threads for the process. The video decoders open it on the I/O pool.
class Gstreamer final {
  public:
    // The public structures of GStreamer 1 and GLib that the decoders read, whose layout GStreamer keeps for every version 1.
    struct MiniObject {
        std::size_t type;
        int referenceCount;
        int lockState;
        unsigned int flags;
        void* copy;
        void* dispose;
        void* free;
        unsigned int privateNumber;
        void* privatePointer;
    };

    struct Buffer {
        MiniObject object;
        void* pool;
        std::uint64_t presentationTime;
        std::uint64_t decodingTime;
        std::uint64_t duration;
        std::uint64_t offset;
        std::uint64_t offsetEnd;
    };

    struct Message {
        MiniObject object;
        std::uint32_t type;
    };

    struct Error {
        std::uint32_t domain;
        int code;
        char* message;
    };

    // The callbacks of an app source, `GstAppSrcCallbacks`.
    struct SourceCallbacks {
        void (*needData)(void* source, unsigned int length, void* data);
        void (*enoughData)(void* source, void* data);
        int (*seekData)(void* source, std::uint64_t offset, void* data);
        std::array<void*, 4> reserved;
    };

    // The functions that the decoders call, with the objects of GStreamer as opaque pointers, and the handle of its core library, whose dependencies bring the signals of GObject.
    struct Library {
        void* handle = nullptr;
        void* (*makeElement)(const char* factory, const char* name) = nullptr;
        void* (*newPipeline)(const char* name) = nullptr;
        int (*addToBin)(void* bin, void* element) = nullptr;
        int (*linkElements)(void* source, void* destination) = nullptr;
        void* (*getStaticPad)(void* element, const char* name) = nullptr;
        int (*linkPads)(void* source, void* sink) = nullptr;
        int (*isPadLinked)(void* pad) = nullptr;
        void* (*getCurrentCaps)(void* pad) = nullptr;
        void* (*getStickyEvent)(void* pad, int type, unsigned int index) = nullptr;
        void (*parseTags)(void* event, void** tags) = nullptr;
        int (*peekTag)(const void* tags, const char* name, unsigned int index, const char** value) = nullptr;
        void* (*capsFromString)(const char* text) = nullptr;
        void* (*getStructure)(const void* caps, unsigned int index) = nullptr;
        const char* (*getStructureName)(const void* structure) = nullptr;
        int (*getStructureInt)(const void* structure, const char* field, int* value) = nullptr;
        void (*unrefMiniObject)(void* object) = nullptr;
        void (*unrefObject)(void* object) = nullptr;
        void* (*sinkObject)(void* object) = nullptr;
        int (*setState)(void* element, int state) = nullptr;
        int (*syncStateWithParent)(void* element) = nullptr;
        void* (*getBus)(void* element) = nullptr;
        void* (*popMessage)(void* bus, std::uint64_t timeout, std::uint32_t types) = nullptr;
        void (*parseError)(void* message, Error** error, char** debug) = nullptr;
        int (*queryDuration)(void* element, int format, std::int64_t* duration) = nullptr;
        int (*seekSimple)(void* element, int format, int flags, std::int64_t position) = nullptr;
        void* (*getSampleBuffer)(void* sample) = nullptr;
        void* (*getSampleCaps)(void* sample) = nullptr;
        std::size_t (*getBufferSize)(void* buffer) = nullptr;
        std::size_t (*extractBuffer)(void* buffer, std::size_t offset, void* target, std::size_t size) = nullptr;
        void* (*newBuffer)(void* allocator, std::size_t size, void* parameters) = nullptr;
        std::size_t (*fillBuffer)(void* buffer, std::size_t offset, const void* source, std::size_t size) = nullptr;
        std::uint32_t (*coreErrorQuark)() = nullptr;
        std::uint32_t (*streamErrorQuark)() = nullptr;
        void (*setSourceCallbacks)(void* source, SourceCallbacks* callbacks, void* data, void (*notify)(void*)) = nullptr;
        void (*setSourceStreamType)(void* source, int type) = nullptr;
        void (*setSourceSize)(void* source, std::int64_t size) = nullptr;
        int (*pushBuffer)(void* source, void* buffer) = nullptr;
        int (*endStream)(void* source) = nullptr;
        void (*setSinkCaps)(void* sink, const void* caps) = nullptr;
        void (*setSinkMaxBuffers)(void* sink, unsigned int count) = nullptr;
        void (*setSinkSync)(void* sink, int sync) = nullptr;
        void* (*pullSample)(void* sink, std::uint64_t timeout) = nullptr;
        void* (*pullPreroll)(void* sink, std::uint64_t timeout) = nullptr;
        int (*isSinkAtEnd)(void* sink) = nullptr;
        void (*freeError)(Error* error) = nullptr;
        void (*freeMemory)(void* memory) = nullptr;
    };

    // The values of `GstState`, `GstStateChangeReturn`, `GstFormat`, `GstMessageType`, `GstSeekFlags` and `GstAppStreamType` that the decoders use.
    static constexpr int kStateNull = 1;
    static constexpr int kStatePaused = 3;
    static constexpr int kStatePlaying = 4;
    static constexpr int kStateChangeFailure = 0;
    static constexpr int kFormatTime = 3;
    static constexpr std::uint32_t kMessageEnd = 1U << 0U;
    static constexpr std::uint32_t kMessageError = 1U << 1U;
    static constexpr std::uint32_t kMessageAsyncDone = 1U << 21U;
    static constexpr int kSeekFlush = 1 << 0;
    static constexpr int kSeekAccurate = 1 << 1;
    static constexpr int kStreamRandomAccess = 2;

    // The `GST_EVENT_TAG` of `GstEventType` and the tag of the way that a picture shows upright, `GST_TAG_IMAGE_ORIENTATION`.
    static constexpr int kEventTag = (80 << 8) | 0x1E;
    static constexpr const char* kOrientationTag = "image-orientation";

    // The values of `GstCoreError` and `GstStreamError` for an element or a codec that the system lacks.
    static constexpr int kCoreMissingPlugin = 12;
    static constexpr int kStreamCodecNotFound = 6;
    static constexpr int kStreamTypeNotFound = 7;

    // A time of GStreamer is in nanoseconds, and its largest value means none.
    static constexpr double kNanoseconds = 1.0e9;
    static constexpr std::uint64_t kNoTime = ~std::uint64_t{0};

    // What the decoders tell a person whose system lacks GStreamer or a part of it.
    static constexpr std::string_view kInstall = "Install GStreamer 1 with its base, good and libav plugins, such as the packages \"gstreamer1.0-plugins-base\", \"gstreamer1.0-plugins-good\" and \"gstreamer1.0-libav\" on Debian and Ubuntu or \"gstreamer1-plugins-base\", \"gstreamer1-plugins-good\" and \"gstreamer1-plugin-libav\" on Fedora.";

    // Loads and starts GStreamer the first time and returns its functions. Throws `core::ContractError` with the result `unsupported` on a system without GStreamer or its library of app elements.
    [[nodiscard]] const Library& open();

  private:
    [[nodiscard]] static std::optional<Library> load();
    [[nodiscard]] static bool findCore(void* core, Library& loading);
    [[nodiscard]] static bool findApp(void* app, Library& loading);

    std::mutex lock;
    bool loaded = false;
    std::optional<Library> library;
};

} // namespace haylen::platform::linux
