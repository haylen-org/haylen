#include "audio/ContractSoundStream.hpp"

#include <format>
#include <stdexcept>

#include "haylen/core/ContractError.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::audio {

// A stream that answers no channels or no sample rate cannot play, so it fails here, before any voice reads it, and releases the stream that no destructor will.
ContractSoundStream::ContractSoundStream(SoundStreamClient stream) : client(stream), format(stream.getFormat()) {
    if (format.channels == 0 || format.sampleRate == 0) {
        client.release();
        throw std::runtime_error("A stream of a plugin answered no channels or no sample rate, which no voice can play.");
    }
}

ContractSoundStream::~ContractSoundStream() {
    client.release();
}

std::uint32_t ContractSoundStream::getChannels() const noexcept {
    return format.channels;
}

std::uint32_t ContractSoundStream::getSampleRate() const noexcept {
    return format.sampleRate;
}

std::uint64_t ContractSoundStream::getLength() {
    return format.frames;
}

// The view lends the memory of the target for the one call, so the stream writes straight into it.
std::uint64_t ContractSoundStream::read(std::span<float> target) {
    const varn::dataview::DataView view = varn::dataview::DataView::wrap(target.data(), target.size_bytes(), {});
    const std::uint64_t frames = client.read(view.handle());
    if (frames * format.channels > target.size()) {
        throw std::runtime_error(std::format("A stream of a plugin answered {} frames for a view that holds {}.", frames, target.size() / format.channels));
    }

    return frames;
}

// A frame beyond the end answers that the stream lacks it, while any other failure of the stream throws.
bool ContractSoundStream::seek(std::uint64_t frame) {
    try {
        client.seek(frame);
    } catch (const core::ContractError& failure) {
        if (failure.getResult() != HAYLEN_RESULT_INVALID) {
            throw;
        }

        return false;
    }

    return true;
}

} // namespace haylen::audio
