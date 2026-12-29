#pragma once

#include <miniaudio.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "audio/SoundData.hpp"
#include "audio/VoiceResampler.hpp"

namespace haylen::audio {

// The miniaudio data source through which a voice plays a streamed sound, as floats in the rate and channels of the file, which the voice converts to the mixer. Fills on the I/O pool decode the file through its package reader into a ring of frames ahead of the voice, and the audio thread only takes frames from the ring, so it never reads the package or waits: it plays silence where the frames have not arrived, and a seek only tells the next fill where to decode from. A looping voice loops without a gap, because the fill decodes the start of its loop again right after the end of the loop.
class ReaderSource final {
    struct Feed;

  public:
    // The job that tops the ring up, which is empty while nothing needs one. It holds only what the voice shares with its fills, so a frame that schedules one allocates nothing.
    class Fill final {
      public:
        Fill() noexcept = default;
        explicit Fill(std::shared_ptr<Feed> value) noexcept : feed(std::move(value)) {}

        void operator()() const;

        [[nodiscard]] explicit operator bool() const noexcept {
            return feed != nullptr;
        }

      private:
        std::shared_ptr<Feed> feed;
    };

    // The share of the frames of the ring that must be free before the next fill starts. The ring holds the seconds of frames that the content of the sound reads ahead.
    static constexpr std::uint64_t kFillDivisor = 4;

    // The frames over which a voice whose cursor moves fades the old place out, and the new one in once it arrives, so the move leaves no step between two samples.
    static constexpr std::uint32_t kLeaveFrames = 256;

    explicit ReaderSource(const SoundData::Content& sound);
    ~ReaderSource();

    ReaderSource(const ReaderSource&) = delete;
    ReaderSource& operator=(const ReaderSource&) = delete;

    [[nodiscard]] ma_data_source* get() noexcept {
        return &base;
    }

    // Loops between two frames of the file instead of over the whole file, so a track plays its intro once and repeats the rest. The frame thread sets it before the voice starts.
    void setLoopRegion(std::uint64_t begin, std::uint64_t end) noexcept;

    // Tells whether the voice plays silence because its ring ran dry while the bytes of its file have not arrived, such as those of a file of the network.
    [[nodiscard]] bool isBuffering() const noexcept;

    // Returns the job that tops the ring up on the I/O pool, while the voice has room in its ring or moved its cursor, and an empty one while a fill runs or nothing needs one. A fill that fails ends the voice, `findFailure` tells why, and no fill starts after it. The frame thread calls it once per frame.
    [[nodiscard]] Fill takeFill();

    // The reason why a fill failed, which ended the voice, or null.
    [[nodiscard]] const std::string* findFailure() const noexcept;

  private:
    static const ma_data_source_vtable kVtable;

    static ma_result read(ma_data_source* source, void* frames, ma_uint64 frameCount, ma_uint64* framesRead);
    static ma_result seek(ma_data_source* source, ma_uint64 frame);
    static ma_result getFormat(ma_data_source* source, ma_format* format, ma_uint32* channels, ma_uint32* sampleRate, ma_channel* channelMap, std::size_t channelMapCapacity);
    static ma_result getCursor(ma_data_source* source, ma_uint64* cursor);
    static ma_result getLength(ma_data_source* source, ma_uint64* length);
    static ma_result setLooping(ma_data_source* source, ma_bool32 looping);

    void enter(float* frames, std::size_t count) noexcept;
    void leave(float* frames, std::size_t count) noexcept;

    // The base stays the first member of this standard-layout class, because miniaudio reaches the source through it.
    ma_data_source_base base{};
    std::shared_ptr<Feed> feed;

    // The audio thread moves the cursor of the voice and the frame thread reads it.
    std::atomic<ma_uint64> cursor{0};

    // The frames of silence after the last frame of the sound that the audio thread did not take yet.
    std::uint32_t trailing = VoiceResampler::kLookahead;

    // Whether the voice played any frame, and after a move of its cursor the frames of the place it left, how many of them it played, and the frames until the new place plays in full.
    bool played = false;
    std::vector<float> left;
    std::size_t leftCount = 0;
    std::size_t leftTaken = 0;
    std::uint32_t entering = 0;
};

} // namespace haylen::audio
