#include "audio/BufferSource.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "audio/SoundData.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::audio {

const ma_data_source_vtable BufferSource::kVtable{&BufferSource::read, &BufferSource::seek, &BufferSource::getFormat, &BufferSource::getCursor, &BufferSource::getLength, nullptr, 0};

BufferSource::BufferSource(std::shared_ptr<const SoundData::Content> value) : sound(std::move(value)) {
    ma_data_source_config config = ma_data_source_config_init();
    config.vtable = &kVtable;
    if (ma_data_source_init(&config, get()) != MA_SUCCESS) {
        throw std::runtime_error("A sound could not be prepared for playback.");
    }
}

BufferSource::~BufferSource() {
    ma_data_source_uninit(get());
}

// A read that reaches the end of the sound comes up short, which the base of the source answers by looping or by ending the voice. The resampler of a voice reads ahead of the frame it plays, so a voice that ends takes as many frames of silence first, which bring the last frames of the sound out.
ma_result BufferSource::read(ma_data_source* source, void* frames, ma_uint64 frameCount, ma_uint64* framesRead) {
    // clang-format off
    return platform::BoundaryGuard::runRealtime(__func__, MA_ERROR, [&]() -> ma_result {
        auto& self = *static_cast<BufferSource*>(source);
        const SoundData::Content& data = *self.sound;
        const ma_uint64 start = self.cursor.load(std::memory_order_relaxed);
        const ma_uint64 count = std::min(frameCount, data.frames - start);
        const auto first = data.samples.begin() + static_cast<std::ptrdiff_t>(start * data.channels);
        std::copy_n(first, static_cast<std::size_t>(count * data.channels), static_cast<float*>(frames));
        self.cursor.store(start + count, std::memory_order_relaxed);
        self.leave(static_cast<float*>(frames), count);

        ma_uint64 delivered = count;
        if (count < frameCount && ma_data_source_is_looping(source) == MA_FALSE) {
            const ma_uint64 silence = std::min<ma_uint64>(frameCount - count, self.trailing);
            std::fill_n(static_cast<float*>(frames) + count * data.channels, silence * data.channels, 0.0F);
            self.trailing -= static_cast<std::uint32_t>(silence);
            delivered += silence;
        }

        if (framesRead != nullptr) {
            *framesRead = delivered;
        }

        return delivered < frameCount ? MA_AT_END : MA_SUCCESS;
    });
    // clang-format on
}

// A voice that loops moves from the end of its loop to the start, where the sound goes on as its file asks.
bool BufferSource::isAtTurn(ma_uint64 place) {
    ma_uint64 loopEnd = 0;
    ma_data_source_get_loop_point_in_pcm_frames(get(), nullptr, &loopEnd);
    return place == sound->frames || place == loopEnd;
}

// The frames of the new place grow while those of the old one, which play on under them, fall by the same share.
void BufferSource::leave(float* frames, ma_uint64 count) noexcept {
    played = played || count > 0;
    const std::uint32_t channels = sound->channels;
    for (ma_uint64 index = 0; index < count && leaving > 0; ++index, ++left, --leaving) {
        const float share = static_cast<float>(leaving) / static_cast<float>(kLeaveFrames);
        for (std::uint32_t channel = 0; channel < channels; ++channel) {
            float& sample = frames[index * channels + channel];
            const float old = left < sound->frames ? sound->samples[static_cast<std::size_t>(left * channels + channel)] : 0.0F;
            sample += (old - sample) * share;
        }
    }
}

ma_result BufferSource::seek(ma_data_source* source, ma_uint64 frame) {
    // clang-format off
    return platform::BoundaryGuard::runRealtime(__func__, MA_ERROR, [&]() -> ma_result {
        auto& self = *static_cast<BufferSource*>(source);
        const ma_uint64 place = self.cursor.load(std::memory_order_relaxed);
        if (self.played && !self.isAtTurn(place)) {
            self.left = place;
            self.leaving = kLeaveFrames;
        }

        self.cursor.store(std::min<ma_uint64>(frame, self.sound->frames), std::memory_order_relaxed);
        self.trailing = VoiceResampler::kLookahead;
        return MA_SUCCESS;
    });
    // clang-format on
}

ma_result BufferSource::getFormat(ma_data_source* source, ma_format* format, ma_uint32* channels, ma_uint32* sampleRate, ma_channel* channelMap, std::size_t channelMapCapacity) {
    // clang-format off
    return platform::BoundaryGuard::runRealtime(__func__, MA_ERROR, [&]() -> ma_result {
        const SoundData::Content& data = *static_cast<BufferSource*>(source)->sound;
        *format = ma_format_f32;
        *channels = data.channels;
        *sampleRate = data.sampleRate;
        if (channelMap != nullptr) {
            ma_channel_map_init_standard(ma_standard_channel_map_default, channelMap, channelMapCapacity, data.channels);
        }

        return MA_SUCCESS;
    });
    // clang-format on
}

ma_result BufferSource::getCursor(ma_data_source* source, ma_uint64* cursor) {
    // clang-format off
    return platform::BoundaryGuard::runRealtime(__func__, MA_ERROR, [&]() -> ma_result {
        *cursor = static_cast<BufferSource*>(source)->cursor.load(std::memory_order_relaxed);
        return MA_SUCCESS;
    });
    // clang-format on
}

ma_result BufferSource::getLength(ma_data_source* source, ma_uint64* length) {
    // clang-format off
    return platform::BoundaryGuard::runRealtime(__func__, MA_ERROR, [&]() -> ma_result {
        *length = static_cast<BufferSource*>(source)->sound->frames;
        return MA_SUCCESS;
    });
    // clang-format on
}

} // namespace haylen::audio
