#include "audio/StreamSource.hpp"

#include <algorithm>
#include <span>
#include <stdexcept>

#include "haylen/platform/AudioStream.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::audio {

const ma_data_source_vtable StreamSource::kVtable{&StreamSource::read, &StreamSource::seek, &StreamSource::getFormat, &StreamSource::getCursor, &StreamSource::getLength, nullptr, 0};

StreamSource::StreamSource(platform::AudioStream& value) : stream(&value) {
    ma_data_source_config config = ma_data_source_config_init();
    config.vtable = &kVtable;
    if (ma_data_source_init(&config, get()) != MA_SUCCESS) {
        throw std::runtime_error("An audio stream could not be prepared for playback.");
    }
}

StreamSource::~StreamSource() {
    ma_data_source_uninit(get());
}

void StreamSource::claim() noexcept {
    token.store(stream->claim(), std::memory_order_release);
}

// Every read fills the whole block, so the voice plays until it is stopped.
ma_result StreamSource::read(ma_data_source* source, void* frames, ma_uint64 frameCount, ma_uint64* framesRead) {
    // clang-format off
    return platform::BoundaryGuard::runRealtime(__func__, MA_ERROR, [&]() -> ma_result {
        auto& self = *static_cast<StreamSource*>(source);
        const std::span output(static_cast<float*>(frames), static_cast<std::size_t>(frameCount) * self.stream->getChannels());
        const std::uint64_t owner = self.token.load(std::memory_order_acquire);
        if (owner == 0) {
            std::ranges::fill(output, 0.0F);
        } else {
            self.stream->read(owner, output);
        }

        self.framesRead.fetch_add(frameCount, std::memory_order_relaxed);

        if (framesRead != nullptr) {
            *framesRead = frameCount;
        }

        return MA_SUCCESS;
    });
    // clang-format on
}

ma_result StreamSource::seek(ma_data_source*, ma_uint64) {
    return platform::BoundaryGuard::runRealtime(__func__, MA_ERROR, [&]() -> ma_result { return MA_NOT_IMPLEMENTED; });
}

ma_result StreamSource::getFormat(ma_data_source* source, ma_format* format, ma_uint32* channels, ma_uint32* sampleRate, ma_channel* channelMap, std::size_t channelMapCapacity) {
    // clang-format off
    return platform::BoundaryGuard::runRealtime(__func__, MA_ERROR, [&]() -> ma_result {
        const platform::AudioStream& stream = *static_cast<StreamSource*>(source)->stream;
        *format = ma_format_f32;
        *channels = stream.getChannels();
        *sampleRate = stream.getSampleRate();
        if (channelMap != nullptr) {
            ma_channel_map_init_standard(ma_standard_channel_map_default, channelMap, channelMapCapacity, stream.getChannels());
        }

        return MA_SUCCESS;
    });
    // clang-format on
}

ma_result StreamSource::getCursor(ma_data_source* source, ma_uint64* cursor) {
    // clang-format off
    return platform::BoundaryGuard::runRealtime(__func__, MA_ERROR, [&]() -> ma_result {
        *cursor = static_cast<StreamSource*>(source)->framesRead.load(std::memory_order_relaxed);
        return MA_SUCCESS;
    });
    // clang-format on
}

// A stream has no end, so it has no length either.
ma_result StreamSource::getLength(ma_data_source*, ma_uint64* length) {
    // clang-format off
    return platform::BoundaryGuard::runRealtime(__func__, MA_ERROR, [&]() -> ma_result {
        *length = 0;
        return MA_NOT_IMPLEMENTED;
    });
    // clang-format on
}

} // namespace haylen::audio
