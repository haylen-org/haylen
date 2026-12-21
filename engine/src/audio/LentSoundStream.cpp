#include "audio/LentSoundStream.hpp"

#include <cstddef>
#include <format>
#include <span>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::audio {

LentSoundStream::LentSoundStream(std::unique_ptr<Decoder::Stream> lent, SoundStreamClient::Format value) noexcept : stream(std::move(lent)), format(value) {}

// The format is read before the stream is lent, so a file that fails to tell its length fails the call that opens it. The receiver owns the lent object from here on and ends it with `release`.
SoundStreamClient LentSoundStream::lend(std::unique_ptr<Decoder::Stream> stream) {
    const SoundStreamClient::Format format{.sampleRate = stream->getSampleRate(), .channels = stream->getChannels(), .frames = stream->getLength(), .next = nullptr};
    auto* lent = new LentSoundStream(std::move(stream), format);
    return lent->getClient();
}

SoundStreamClient::Format LentSoundStream::getFormat() noexcept {
    return format;
}

std::uint64_t LentSoundStream::read(varn_dataview* target) {
    const varn::dataview::DataView view = varn::dataview::DataView::share(target);
    const std::size_t floats = view.size() / sizeof(float);
    if (floats % stream->getChannels() != 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A view of {} bytes holds no whole frames of {} channels of 32-bit floats.", view.size(), stream->getChannels()));
    }

    const std::span<float> samples(reinterpret_cast<float*>(view.data()), floats);
    return stream->read(samples);
}

void LentSoundStream::seek(std::uint64_t frame) {
    if (!stream->seek(frame)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The frame {} lies beyond the end of the stream.", frame));
    }
}

void LentSoundStream::release() noexcept {
    delete this;
}

} // namespace haylen::audio
