#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/io/PackageReader.hpp"
#include "platform/NativeVideoDecoder.hpp"
#include "runtime/linux/Gstreamer.hpp"
#include "runtime/linux/Signal.hpp"

namespace haylen::platform::linux {

// Decodes a video file of the package with GStreamer: an app source reads the file through its reader at the offsets that the demuxer asks for, `decodebin` picks the decoders that the system has, hardware ones first, and an app sink takes the picture as RGBA and another the sound as interleaved floats of one or two channels. The pipeline decodes ahead on threads of its own while the reads take what it decoded, so a read waits only for a picture or sound that is not decoded yet.
class VideoDecoder final : public NativeVideoDecoder {
  public:
    // Opens the file. Throws `core::ContractError` with the result `unsupported` where the system lacks GStreamer or the plugins of the format, and `std::runtime_error` for a file that holds no picture or does not decode.
    VideoDecoder(std::shared_ptr<Gstreamer> gstreamer, std::shared_ptr<io::PackageReader> file, std::string_view path);
    ~VideoDecoder() override;

    VideoDecoder(const VideoDecoder&) = delete;
    VideoDecoder& operator=(const VideoDecoder&) = delete;

    [[nodiscard]] const Info& getInfo() const noexcept override {
        return info;
    }
    Read readFrame(Frame& frame) override;
    bool readAudio(std::vector<float>& samples, double until) override;
    void seek(double seconds) override;

  private:
    // The formats that the sinks take, and how many decoded samples each holds before the decoding waits for the reads.
    static constexpr const char* kPictureCaps = "video/x-raw,format=RGBA";
    static constexpr const char* kSoundCaps = "audio/x-raw,format=F32LE,layout=interleaved,channels=[1,2]";
    static constexpr unsigned int kPictureSamples = 4;
    static constexpr unsigned int kSoundSamples = 32;

    // The most bytes that one read of the source hands the demuxer, and how long the decoder waits for the pipeline to start and for each sample, in nanoseconds, before it reports that the decoding stalled.
    static constexpr std::uint32_t kMostRead = 256U * 1024U;
    static constexpr std::uint64_t kStartWait = 10'000'000'000;
    static constexpr std::uint64_t kPullStep = 100'000'000;
    static constexpr std::uint64_t kStallWait = 10'000'000'000;

    // The ends of the branches, which stay null until `decodebin` finds a stream of their kind.
    struct Sinks {
        void* picture = nullptr;
        void* sound = nullptr;
    };

    static void needData(void* source, unsigned int length, void* data);
    static int seekData(void* source, std::uint64_t offset, void* data);
    static void addPad(void* element, void* pad, void* data);

    void build();
    [[nodiscard]] void* addElement(const char* factory);
    void start();
    void feed(unsigned int length);
    [[nodiscard]] std::size_t readChunk(unsigned int length);
    void link(void* pad);
    void addBranch(const char* convertName, const char* caps, unsigned int samples, void* pad, void*& kept);
    [[nodiscard]] Sinks getSinks();
    void readFormats();
    // Reads the way that the pictures show upright from the tags of their stream, which reach the sink before its first picture.
    void readTurn(void* sink);
    [[nodiscard]] void* pull(void* sink);
    void checkPipeline(std::uint64_t timeout);
    void checkStreaming();
    [[noreturn]] void fail(void* message);
    void release() noexcept;

    std::shared_ptr<Gstreamer> owner;
    const Gstreamer::Library& gst;
    std::shared_ptr<io::PackageReader> file;
    std::string path;
    Info info;

    void* pipeline = nullptr;
    void* source = nullptr;
    void* bus = nullptr;
    Signal padAdded;
    Gstreamer::SourceCallbacks callbacks{.needData = &VideoDecoder::needData, .enoughData = nullptr, .seekData = &VideoDecoder::seekData, .reserved = {}};

    // The branches that the threads of the pipeline link as `decodebin` finds the streams of the file, with the plugin that the system lacks for one, and the reads of the source with the failure of the last one. No call of GStreamer runs under the lock, since its threads hold locks of their own as they call back and would wait for each other.
    std::mutex streaming;
    void* pictureSink = nullptr;
    void* soundSink = nullptr;
    std::string missingElement;
    std::uint64_t readOffset = 0;
    std::vector<std::uint8_t> chunk;
    std::string readFailure;

    std::vector<float> decodedSound;
    double soundTime = 0.0;
    bool hasSound = false;
    bool soundEnded = true;

    // A seek lands on the time it asks for, and the reads drop what the pipeline decoded before that time.
    double seekTarget = 0.0;
};

} // namespace haylen::platform::linux
