#include "audio/MiniaudioStream.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <utility>

#include "audio/VorbisStream.hpp"
#include "haylen/io/PackageReader.hpp"
#include "platform/BoundaryGuard.hpp"

namespace haylen::audio {

MiniaudioStream::MiniaudioStream(std::shared_ptr<io::PackageReader> value) : reader(std::move(value)) {
    if (VorbisStream::isVorbis(*reader)) {
        vorbis = std::make_unique<VorbisStream>(*reader);
        return;
    }

    window.resize(kWindowSize);
    const ma_decoder_config config = ma_decoder_config_init(ma_format_f32, 0, 0);
    if (ma_decoder_init(&MiniaudioStream::onRead, &MiniaudioStream::onSeek, this, &config, &decoder) != MA_SUCCESS) {
        rethrowFailure();
        throw std::runtime_error("Audio data is not a supported WAV, FLAC, MP3 or Ogg Vorbis file.");
    }
}

MiniaudioStream::~MiniaudioStream() {
    if (!vorbis) {
        ma_decoder_uninit(&decoder);
    }
}

// The callbacks never let an exception into the decoder, which is C code, and a reader that failed once is not read again.
ma_result MiniaudioStream::onRead(ma_decoder* source, void* buffer, std::size_t bytesToRead, std::size_t* bytesRead) {
    // clang-format off
    return platform::BoundaryGuard::runRealtime(__func__, MA_ERROR, [&]() -> ma_result {
        auto& self = *static_cast<MiniaudioStream*>(source->pUserData);
        *bytesRead = 0;
        if (self.failure) {
            return MA_IO_ERROR;
        }

        try {
            *bytesRead = self.fetch({static_cast<std::uint8_t*>(buffer), bytesToRead});
        } catch (...) {
            self.failure = std::current_exception();
            return MA_IO_ERROR;
        }

        return *bytesRead == 0 && bytesToRead > 0 ? MA_AT_END : MA_SUCCESS;
    });
    // clang-format on
}

// Positions outside the file move to its nearest end, as they do for a file in memory.
ma_result MiniaudioStream::onSeek(ma_decoder* source, ma_int64 offset, ma_seek_origin origin) {
    // clang-format off
    return platform::BoundaryGuard::runRealtime(__func__, MA_ERROR, [&]() -> ma_result {
        auto& self = *static_cast<MiniaudioStream*>(source->pUserData);
        const auto size = static_cast<ma_int64>(std::min<std::uint64_t>(self.reader->getSize(), std::numeric_limits<ma_int64>::max()));
        ma_int64 base = 0;
        if (origin == ma_seek_origin_current) {
            base = static_cast<ma_int64>(self.position);
        } else if (origin == ma_seek_origin_end) {
            base = size;
        }

        self.position = static_cast<std::uint64_t>(std::clamp(base + offset, ma_int64{0}, size));
        return MA_SUCCESS;
    });
    // clang-format on
}

std::size_t MiniaudioStream::fetch(std::span<std::uint8_t> target) {
    std::size_t filled = 0;
    while (filled < target.size()) {
        const std::span<std::uint8_t> rest = target.subspan(filled);
        const bool inWindow = position >= windowOffset && position < windowOffset + windowSize;
        if (!inWindow && rest.size() >= window.size()) {
            const std::size_t count = reader->read(position, rest);
            if (count == 0) {
                break;
            }

            position += count;
            filled += count;
            continue;
        }

        if (!inWindow) {
            windowOffset = position;
            windowSize = reader->read(position, window);
            if (windowSize == 0) {
                break;
            }
        }

        const auto start = static_cast<std::size_t>(position - windowOffset);
        const std::size_t count = std::min(rest.size(), windowSize - start);
        std::copy_n(window.begin() + static_cast<std::ptrdiff_t>(start), count, rest.begin());
        position += count;
        filled += count;
    }

    return filled;
}

std::uint32_t MiniaudioStream::getChannels() const noexcept {
    return vorbis ? vorbis->getChannels() : decoder.outputChannels;
}

std::uint32_t MiniaudioStream::getSampleRate() const noexcept {
    return vorbis ? vorbis->getSampleRate() : decoder.outputSampleRate;
}

std::uint64_t MiniaudioStream::getLength() {
    if (vorbis) {
        return vorbis->getLength();
    }

    ma_uint64 frames = 0;
    ma_decoder_get_length_in_pcm_frames(&decoder, &frames);
    rethrowFailure();
    return frames;
}

std::uint64_t MiniaudioStream::read(std::span<float> target) {
    if (vorbis) {
        return vorbis->read(target);
    }

    ma_uint64 decoded = 0;
    ma_decoder_read_pcm_frames(&decoder, target.data(), target.size() / decoder.outputChannels, &decoded);
    rethrowFailure();
    return decoded;
}

bool MiniaudioStream::seek(std::uint64_t frame) {
    if (vorbis) {
        return vorbis->seek(frame);
    }

    const ma_result result = ma_decoder_seek_to_pcm_frame(&decoder, frame);
    rethrowFailure();
    return result == MA_SUCCESS;
}

void MiniaudioStream::rethrowFailure() {
    if (failure) {
        std::rethrow_exception(failure);
    }
}

} // namespace haylen::audio
