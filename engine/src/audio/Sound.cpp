#include "haylen/audio/Sound.hpp"

#include <miniaudio.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "audio/LiveSourceStream.hpp"
#include "audio/SampleRules.hpp"
#include "audio/SamplesStream.hpp"
#include "audio/SoundData.hpp"
#include "haylen/audio/Decoder.hpp"
#include "haylen/audio/Decoders.hpp"
#include "haylen/io/PackageReader.hpp"

namespace haylen::audio {

Sound Sound::decode(const Decoders& decoders, std::shared_ptr<io::PackageReader> reader, std::string_view name) {
    if (!reader) {
        throw std::invalid_argument("A decoded sound needs a reader of its file.");
    }

    const std::unique_ptr<Decoder::Stream> stream = decoders.open(std::move(reader));
    SoundData::Content decoded{.channels = stream->getChannels(), .sampleRate = stream->getSampleRate()};
    if (decoded.channels == 0) {
        throw std::runtime_error("Audio data contains no samples.");
    }

    if (decoded.channels > MA_MAX_CHANNELS) {
        throw std::runtime_error(std::format("The sound declares {} channels, while a sound takes from 1 to {}. Convert the sound to fewer channels, such as 2.", decoded.channels, MA_MAX_CHANNELS));
    }

    // Some formats only know their length after a full scan, so frames are read in chunks until the stream runs dry.
    std::array<float, 4096> chunk{};
    const std::size_t framesPerChunk = chunk.size() / decoded.channels;
    const std::span<float> whole = std::span(chunk).first(framesPerChunk * decoded.channels);
    for (;;) {
        const std::uint64_t read = stream->read(whole);
        if (decoded.samples.size() + read * decoded.channels > kMaxSamples) {
            throw std::runtime_error("The audio decodes to more than " + std::to_string(kMaxSamples) + " samples, so it plays only as a stream.");
        }

        const std::span<const float> samples = whole.first(static_cast<std::size_t>(read) * decoded.channels);
        SampleRules::requireFinite(samples, name);
        decoded.samples.insert(decoded.samples.end(), samples.begin(), samples.end());
        if (read < framesPerChunk) {
            break;
        }
    }

    decoded.frames = decoded.samples.size() / decoded.channels;
    if (decoded.frames == 0) {
        throw std::runtime_error("Audio data contains no samples.");
    }

    return Sound(std::make_shared<SoundData>(std::move(decoded)));
}

Sound Sound::fromSamples(std::span<const float> samples, std::uint32_t channels, std::uint32_t sampleRate) {
    if (channels == 0 || sampleRate == 0) {
        throw std::invalid_argument("Raw audio needs a sample rate and channels.");
    }

    if (samples.size() % channels != 0) {
        throw std::invalid_argument("Raw audio samples come in whole frames, one sample for every channel.");
    }

    if (samples.empty()) {
        throw std::runtime_error("Audio data contains no samples.");
    }

    SampleRules::requireFinite(samples, {});
    SoundData::Content decoded{.samples = std::vector<float>(samples.begin(), samples.end()), .channels = channels, .sampleRate = sampleRate, .frames = samples.size() / channels};
    return Sound(std::make_shared<SoundData>(std::move(decoded)));
}

Sound Sound::fromSamples(std::span<const std::int16_t> samples, std::uint32_t channels, std::uint32_t sampleRate) {
    std::vector<float> converted(samples.size());
    std::ranges::transform(samples, converted.begin(), [](std::int16_t sample) { return static_cast<float>(sample) / 32768.0F; });
    return fromSamples(converted, channels, sampleRate);
}

Sound Sound::stream(const Decoders& decoders, std::shared_ptr<io::PackageReader> reader, std::string name) {
    if (!reader) {
        throw std::invalid_argument("A streamed sound needs a reader of its file.");
    }

    std::shared_ptr<const Decoder> decoder = decoders.find(*reader);
    std::unique_ptr<Decoder::Stream> header = decoder->open(reader);

    // clang-format off
    return makeStreamed(std::move(header), [decoder = std::move(decoder), reader = std::move(reader)] {
        return decoder->open(reader);
    }, true, std::move(name));
    // clang-format on
}

Sound Sound::fromStreams(std::function<std::unique_ptr<Decoder::Stream>()> openStream) {
    if (!openStream) {
        throw std::invalid_argument("A streamed sound needs the function that opens its streams.");
    }

    std::unique_ptr<Decoder::Stream> header = openStream();
    return makeStreamed(std::move(header), std::move(openStream), true, {});
}

Sound Sound::live(const Decoders& decoders, std::shared_ptr<io::PackageReader> first, std::function<std::shared_ptr<io::PackageReader>()> openReader, std::string name) {
    if (!first || !openReader) {
        throw std::invalid_argument("A live sound needs the first reader of its source and the function that opens one for each voice.");
    }

    std::shared_ptr<const Decoder> decoder = decoders.find(*first);
    std::unique_ptr<Decoder::Stream> header = decoder->open(std::move(first));
    const std::uint32_t channels = header->getChannels();
    const std::uint32_t sampleRate = header->getSampleRate();

    // clang-format off
    return makeStreamed(std::move(header), [decoder = std::move(decoder), openReader = std::move(openReader), channels, sampleRate]() -> std::unique_ptr<Decoder::Stream> {
        std::shared_ptr<io::PackageReader> reader = openReader();
        if (!reader) {
            throw std::runtime_error("The function that opens the readers of a live sound opened none for a voice.");
        }

        return std::make_unique<LiveSourceStream>(decoder, std::move(reader), channels, sampleRate);
    }, false, std::move(name));
    // clang-format on
}

Sound Sound::makeStreamed(std::unique_ptr<Decoder::Stream> header, std::function<std::unique_ptr<Decoder::Stream>()> openStream, bool seekable, std::string name) {
    if (!header) {
        throw std::runtime_error("The function that opens the streams of a sound opened none.");
    }

    SoundData::Content streamed{.channels = header->getChannels(), .sampleRate = header->getSampleRate(), .seekable = seekable, .readAhead = header->getReadAhead(), .name = std::move(name)};

    // Every voice of the sound keeps up to a second of its frames ahead, so the format of its stream bounds what a voice allocates.
    const auto maxSampleRate = static_cast<std::uint32_t>(ma_standard_sample_rate_max);
    const auto maxChannels = static_cast<std::uint32_t>(MA_MAX_CHANNELS);
    if (streamed.channels == 0 || streamed.sampleRate == 0 || streamed.sampleRate > maxSampleRate || streamed.channels > maxChannels) {
        throw std::runtime_error(std::format("The sound declares a sample rate of {} with {} channels, while a streamed sound takes a sample rate from 1 to {} and from 1 to {} channels. Convert the sound to a format in that range, such as 48000 with 2 channels.", streamed.sampleRate, streamed.channels, maxSampleRate, maxChannels));
    }

    // A live source tells no length, and finding one would read it to its end.
    streamed.frames = seekable ? header->getLength() : 0;
    streamed.openStream = std::move(openStream);
    return Sound(std::make_shared<SoundData>(std::move(streamed)));
}

std::unique_ptr<Decoder::Stream> Sound::open() const {
    if (data == nullptr) {
        throw std::logic_error("An empty sound has no frames to read.");
    }

    std::shared_ptr<const SoundData::Content> content = data->getContent();
    if (content->openStream) {
        return content->openStream();
    }

    return std::make_unique<SamplesStream>(std::move(content));
}

bool Sound::isSeekable() const {
    return data != nullptr && data->getContent()->seekable;
}

bool Sound::isStreamed() const {
    return data != nullptr && data->getContent()->openStream != nullptr;
}

std::uint32_t Sound::getChannels() const {
    return data != nullptr ? data->getContent()->channels : 0;
}

std::uint32_t Sound::getSampleRate() const {
    return data != nullptr ? data->getContent()->sampleRate : 0;
}

std::uint64_t Sound::getFrameCount() const {
    return data != nullptr ? data->getContent()->frames : 0;
}

float Sound::getDuration() const {
    if (data == nullptr) {
        return 0.0F;
    }

    const std::shared_ptr<const SoundData::Content> content = data->getContent();
    return content->sampleRate > 0 ? static_cast<float>(static_cast<double>(content->frames) / content->sampleRate) : 0.0F;
}

} // namespace haylen::audio
