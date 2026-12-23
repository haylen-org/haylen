#include "haylen/audio/Waveform.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>

#include "audio/SoundData.hpp"
#include "haylen/audio/Decoder.hpp"
#include "haylen/audio/Sound.hpp"

namespace haylen::audio {

Waveform Waveform::measure(const Sound& sound, std::size_t columns) {
    if (!sound.isValid()) {
        throw std::invalid_argument("A waveform needs a sound.");
    }

    if (columns == 0 || columns > kMaxColumns) {
        throw std::invalid_argument("A waveform takes from 1 to " + std::to_string(kMaxColumns) + " columns.");
    }

    const std::shared_ptr<const SoundData::Content> content = sound.getData()->getContent();
    Waveform waveform;
    waveform.columns.assign(columns, {.low = std::numeric_limits<float>::max(), .high = std::numeric_limits<float>::lowest()});
    if (!content->openStream) {
        waveform.add(content->samples, content->channels, 0, content->frames);
        waveform.finish();
        return waveform;
    }

    // A streamed sound decodes in chunks of whole frames, so it measures in bounded memory.
    std::array<float, 16384> chunk{};
    const std::size_t framesPerChunk = chunk.size() / content->channels;
    const std::span<float> whole = std::span(chunk).first(framesPerChunk * content->channels);
    std::uint64_t frames = content->frames;
    if (frames == 0) {
        const std::unique_ptr<Decoder::Stream> counting = content->openStream();
        for (std::uint64_t read = counting->read(whole); read > 0; read = counting->read(whole)) {
            frames += read;
        }
    }

    const std::unique_ptr<Decoder::Stream> stream = content->openStream();
    std::uint64_t first = 0;
    while (first < frames) {
        const std::uint64_t read = stream->read(whole);
        if (read == 0) {
            break;
        }

        const std::uint64_t kept = std::min(read, frames - first);
        waveform.add(std::span<const float>(chunk).first(static_cast<std::size_t>(kept * content->channels)), content->channels, first, frames);
        first += kept;
    }

    waveform.finish();
    return waveform;
}

void Waveform::add(std::span<const float> samples, std::uint32_t channels, std::uint64_t first, std::uint64_t frames) {
    const std::uint64_t count = columns.size();
    const std::size_t added = samples.size() / channels;
    for (std::size_t frame = 0; frame < added; ++frame) {
        Column& column = columns[static_cast<std::size_t>((first + frame) * count / frames)];
        for (std::uint32_t channel = 0; channel < channels; ++channel) {
            const float sample = samples[frame * channels + channel];
            column.low = std::min(column.low, sample);
            column.high = std::max(column.high, sample);
        }
    }
}

void Waveform::finish() noexcept {
    for (Column& column : columns) {
        if (column.low > column.high) {
            column = {};
        }
    }
}

Waveform::Column Waveform::getRange(double begin, double end) const noexcept {
    if (columns.empty()) {
        return {};
    }

    const auto count = static_cast<double>(columns.size());
    const auto last = columns.size() - 1;
    const std::size_t from = std::min(last, static_cast<std::size_t>(std::max(0.0, std::floor(begin * count))));
    const std::size_t to = std::clamp(static_cast<std::size_t>(std::max(0.0, std::ceil(end * count))), from + 1, columns.size());
    Column range{.low = columns[from].low, .high = columns[from].high};
    for (std::size_t index = from + 1; index < to; ++index) {
        range.low = std::min(range.low, columns[index].low);
        range.high = std::max(range.high, columns[index].high);
    }

    return range;
}

} // namespace haylen::audio
