#include "haylen/audio/LiveStream.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <span>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/platform/AudioStream.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::audio {

LiveStream::LiveStream(std::shared_ptr<platform::AudioStream> lent) noexcept : stream(std::move(lent)) {}

// The receiver owns the lent object from here on and ends it with `release`.
SoundStreamClient LiveStream::lend(std::shared_ptr<platform::AudioStream> stream) {
    auto* lent = new LiveStream(std::move(stream));
    return lent->getClient();
}

std::shared_ptr<platform::AudioStream> LiveStream::find(SoundStreamClient stream) noexcept {
    const auto* lent = dynamic_cast<const LiveStream*>(SoundStreamProvider::findProvider(stream.getObject()));
    return lent != nullptr ? lent->stream : nullptr;
}

SoundStreamClient::Format LiveStream::getFormat() noexcept {
    return {.sampleRate = stream->getSampleRate(), .channels = stream->getChannels(), .frames = 0, .next = nullptr};
}

std::uint64_t LiveStream::read(varn_dataview* target) {
    const varn::dataview::DataView view = varn::dataview::DataView::share(target);
    const std::size_t channels = stream->getChannels();
    const std::size_t floats = view.size() / sizeof(float);
    if (floats % channels != 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A view of {} bytes holds no whole frames of {} channels of 32-bit floats.", view.size(), channels));
    }

    if (reader == 0) {
        reader = stream->claim();
    }

    const std::size_t frames = std::min(floats / channels, stream->getBufferedFrames());
    const std::span<float> samples(reinterpret_cast<float*>(view.data()), frames * channels);
    stream->read(reader, samples);
    return frames;
}

void LiveStream::seek(std::uint64_t frame) {
    throw core::ContractError(HAYLEN_RESULT_FAILED, std::format("A live stream plays from where it is, so it cannot move to the frame {}.", frame));
}

void LiveStream::release() noexcept {
    delete this;
}

} // namespace haylen::audio
