#pragma once

#include <miniaudio.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>

#include "audio/SoundData.hpp"
#include "audio/VoiceResampler.hpp"

namespace haylen::audio {

// The miniaudio data source through which a voice reads the samples of a decoded sound, which every voice of the sound shares. The mixing thread moves the cursor of the voice while the frame thread reads it, so the cursor is atomic.
class BufferSource final {
  public:
    // The frames over which a voice whose cursor moves goes from the old place to the new one, so the move leaves no step between two samples.
    static constexpr std::uint32_t kLeaveFrames = 256;

    explicit BufferSource(std::shared_ptr<const SoundData::Content> value);
    ~BufferSource();

    BufferSource(const BufferSource&) = delete;
    BufferSource& operator=(const BufferSource&) = delete;

    [[nodiscard]] ma_data_source* get() noexcept {
        return &base;
    }

  private:
    static const ma_data_source_vtable kVtable;

    static ma_result read(ma_data_source* source, void* frames, ma_uint64 frameCount, ma_uint64* framesRead);
    static ma_result seek(ma_data_source* source, ma_uint64 frame);
    static ma_result getFormat(ma_data_source* source, ma_format* format, ma_uint32* channels, ma_uint32* sampleRate, ma_channel* channelMap, std::size_t channelMapCapacity);
    static ma_result getCursor(ma_data_source* source, ma_uint64* cursor);
    static ma_result getLength(ma_data_source* source, ma_uint64* length);

    [[nodiscard]] bool isAtTurn(ma_uint64 place);
    void leave(float* frames, ma_uint64 count) noexcept;

    // The base stays the first member of this standard-layout class, because miniaudio reaches the source through it.
    ma_data_source_base base{};
    std::shared_ptr<const SoundData::Content> sound;
    std::atomic<ma_uint64> cursor{0};

    // The frames of silence after the last frame of the sound that the mixing thread did not take yet.
    std::uint32_t trailing = VoiceResampler::kLookahead;

    // Whether the voice played any frame, and after a move of its cursor the next frame of the place it left with the frames until that place falls silent.
    bool played = false;
    ma_uint64 left = 0;
    std::uint32_t leaving = 0;
};

} // namespace haylen::audio
