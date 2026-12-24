#pragma once

#include <media/NdkImageReader.h>
#include <media/NdkMediaCodec.h>
#include <media/NdkMediaDataSource.h>
#include <media/NdkMediaExtractor.h>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <sys/types.h>
#include <vector>

#include "audio/Resampler.hpp"
#include "haylen/io/PackageReader.hpp"
#include "platform/NativeVideoDecoder.hpp"
#include "runtime/android/YuvImage.hpp"

namespace haylen::platform::android {

// Decodes a video file of the package with MediaExtractor and MediaCodec of the NDK, which read the file through a media data source over the package by range. The picture and the sound each have an extractor and a codec of their own, so they decode at their own pace. The picture decodes into the surface of an image reader, whose images describe their planes of YUV, which turn into RGBA, whatever layout the decoder of the device writes. The media data source needs Android 9, so earlier versions decode no video.
class VideoDecoder final : public NativeVideoDecoder {
  public:
    // Opens the file and starts its codecs. Throws `std::runtime_error` for a file that Android cannot play or that holds no picture.
    VideoDecoder(std::shared_ptr<io::PackageReader> file, std::string_view path);
    ~VideoDecoder() override;

    VideoDecoder(const VideoDecoder&) = delete;
    VideoDecoder& operator=(const VideoDecoder&) = delete;

    // Whether this version of Android has the media data source that the decoder reads the package through.
    [[nodiscard]] static bool isAvailable() noexcept;

    [[nodiscard]] const Info& getInfo() const noexcept override {
        return info;
    }
    Read readFrame(Frame& frame) override;
    bool readAudio(std::vector<float>& samples, double until) override;
    void seek(double seconds) override;

  private:
    // One track with its extractor, its codec and the end of its input and output.
    struct Track {
        AMediaDataSource* source = nullptr;
        AMediaExtractor* extractor = nullptr;
        AMediaCodec* codec = nullptr;
        bool inputEnded = false;
        bool outputEnded = false;
    };

    // How long a read waits for the codec at most each time, and how many waits without output a read accepts before the codec counts as stuck. A picture that the codec rendered reaches the image reader shortly after.
    static constexpr std::int64_t kWaitMicroseconds = 10000;
    static constexpr int kPatience = 300;
    static constexpr int kImagePatience = 100;
    // The keys and the values of the colors and of the turn of a video in `MediaFormat`, which the NDK names only from Android 9 on.
    static constexpr const char* kColorStandard = "color-standard";
    static constexpr const char* kColorRange = "color-range";
    // The clockwise turn in degrees that shows the pictures of a video upright, which the codec leaves to whoever reads its images.
    static constexpr const char* kRotation = "rotation-degrees";
    static constexpr std::int32_t kStandardBt709 = 1;
    static constexpr std::int32_t kStandardBt601Pal = 2;
    static constexpr std::int32_t kStandardBt601Ntsc = 4;
    static constexpr std::int32_t kStandardBt2020 = 6;
    static constexpr std::int32_t kRangeFull = 1;
    static constexpr std::int32_t kRangeLimited = 2;
    // The `COLOR_FormatYUV420Flexible` of `MediaCodecInfo.CodecCapabilities`, which the NDK does not name.
    static constexpr std::int32_t kFlexibleYuv = 0x7F420888;

    static ssize_t readAt(void* data, off64_t offset, void* buffer, size_t size);
    static ssize_t getSize(void* data);
    static void close(void* data);

    void open();

    // Opens the extractor of the first track whose MIME type starts with the prefix, and returns its format, or null without one.
    [[nodiscard]] AMediaFormat* openTrack(Track& track, std::string_view prefix);

    // Reads the track through a media data source over the package, which came with Android 9.
    void attachSource(Track& track) __attribute__((availability(android, introduced = 28)));
    // Starts the codec of a track with its format, which it deletes.
    void startCodec(Track& track, AMediaFormat* format, bool picture);
    void feed(Track& track);
    // Keeps the matrix and the range that the format of the picture names, first the file and then its decoder.
    void readColors(AMediaFormat& format) noexcept;
    // Takes the image that the codec rendered into the image reader and turns it into RGBA.
    void takeImage(Frame& frame);
    void release(Track& track) noexcept;
    // Whether the index that a decoder answered instead of a buffer is an error.
    [[nodiscard]] static bool isFailure(ssize_t index) noexcept;
    [[noreturn]] void fail(std::string_view what) const;

    // Converts the decoded sound to the rate the video reported when it opened, for a codec whose output runs at another rate, as the sound of HE-AAC with an implicit SBR runs at twice the rate of its track.
    void setSoundRate(std::uint32_t rate);

    std::string path;
    std::shared_ptr<io::PackageReader> file;
    Info info;
    Track picture;
    Track sound;
    AImageReader* images = nullptr;
    gpu::ColorMatrix matrix = gpu::ColorMatrix::Unknown;
    gpu::ColorRange range = gpu::ColorRange::Unknown;
    double skipUntil = 0.0;
    double soundTime = 0.0;
    std::uint32_t soundChannels = 0;
    std::uint32_t soundRate = 0;
    bool floatSound = false;
    std::unique_ptr<audio::Resampler> resampler;
    std::vector<float> decodedSound;
};

} // namespace haylen::platform::android
