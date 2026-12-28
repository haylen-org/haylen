#include "audio/OpusStream.hpp"

#include <algorithm>
#include <optional>
#include <stdexcept>
#include <utility>

#include <opus_multistream.h>

#include "audio/OggChannels.hpp"

namespace haylen::audio {

bool OpusStream::isOpus(io::PackageReader& reader) {
    return OggPageIndex::startsWith(reader, kIdentification);
}

OpusStream::OpusStream(std::shared_ptr<io::PackageReader> value) : packets(std::move(value), kLargestFrames) {
    open();
}

OpusStream::~OpusStream() = default;

void OpusStream::Closer::operator()(OpusMSDecoder* value) const noexcept {
    opus_multistream_decoder_destroy(value);
}

// The identification header and the tags come before the sound, which starts on a page of its own.
void OpusStream::open() {
    if (!packets.read()) {
        throw std::runtime_error("The audio data does not decode as an Ogg Opus file.");
    }

    readHeader(packets.getPacket());
    if (!packets.skip()) {
        throw std::runtime_error("The Ogg Opus file ends before its sound. Export the sound again, or copy the file again from where it came.");
    }

    firstPage = packets.getNextPage();
    findOrigin();
    start += origin;
    cursor = start;
    rewind();
}

// The numbers of the header are little-endian: the version at byte 8, the channels, two bytes of pre-skip, four of the rate of the recording, two of the gain and the family of the channels, whose table follows for more than one coded stream.
void OpusStream::readHeader(std::span<const std::uint8_t> header) {
    const bool whole = header.size() >= kHeaderSize && std::ranges::equal(header.first(kIdentification.size()), kIdentification);
    if (!whole || (header[8] & 0xF0U) != 0 || header[9] == 0) {
        throw std::runtime_error("The audio data does not decode as an Ogg Opus file.");
    }

    channels = header[9];
    start = header[10] | static_cast<std::uint32_t>(header[11]) << 8U;
    const auto gain = static_cast<std::int16_t>(header[16] | static_cast<std::uint32_t>(header[17]) << 8U);
    const std::uint8_t family = header[18];

    int streams = 1;
    int coupled = channels == 2 ? 1 : 0;
    std::vector<std::uint8_t> mapping{0, 1};
    if (family != 0) {
        const std::span<const std::uint8_t> table = header.subspan(kHeaderSize);
        if (family != 1 && family != 255) {
            throw std::runtime_error("The Ogg Opus file holds a sound field, which has no speakers. Export the sound in stereo or in a layout of speakers up to 7.1.");
        }

        if (table.size() < 2 + std::size_t{channels}) {
            throw std::runtime_error("The audio data does not decode as an Ogg Opus file.");
        }

        streams = table[0];
        coupled = table[1];
        mapping.resize(channels);
        for (std::size_t channel = 0; channel < channels; ++channel) {
            mapping[channel] = table[2 + (family == 1 ? OggChannels::toFile(channel, channels) : channel)];
        }
    }

    // The decoder refuses a table that names more streams than it holds, and a header without a table takes at most two channels.
    int error = OPUS_BAD_ARG;
    if (family != 0 || channels <= 2) {
        opus.reset(opus_multistream_decoder_create(static_cast<opus_int32>(kSampleRate), static_cast<int>(channels), streams, coupled, mapping.data(), &error));
    }

    if (error != OPUS_OK || opus_multistream_decoder_ctl(opus.get(), OPUS_SET_GAIN(gain)) != OPUS_OK) {
        throw std::runtime_error("The audio data does not decode as an Ogg Opus file.");
    }

    decoded.resize(kLargestPacket * channels);
}

// The granule position of the first page that a packet ends on counts the frames up to there, so the frames before those packets were cut away. A page that also ends the file may count fewer than its packets hold.
void OpusStream::findOrigin() {
    std::uint64_t frames = 0;
    packets.restart(firstPage);
    while (packets.read()) {
        frames += countFrames(packets.getPacket());
        if (packets.isPageDone()) {
            origin = std::max(packets.getPage().getGranule(), frames) - frames;
            return;
        }
    }
}

std::uint64_t OpusStream::getLength() {
    const std::optional<OggPage> last = packets.getIndex().readLast();
    if (!last || last->getStream() != packets.getStream()) {
        return 0;
    }

    return std::max(last->getGranule(), start) - start;
}

std::uint64_t OpusStream::read(std::span<float> target) {
    const std::size_t frames = target.size() / channels;
    std::size_t done = 0;
    if (!moveTo(cursor)) {
        return 0;
    }

    while (done < frames) {
        if (decodedTaken == decodedFrames && !decode()) {
            break;
        }

        const std::size_t count = std::min(frames - done, decodedFrames - decodedTaken);
        std::copy_n(decoded.begin() + static_cast<std::ptrdiff_t>(decodedTaken * channels), count * channels, target.begin() + static_cast<std::ptrdiff_t>(done * channels));
        decodedTaken += count;
        position += count;
        done += count;
    }

    cursor = position;
    return done;
}

bool OpusStream::seek(std::uint64_t frame) {
    cursor = start + frame;
    const std::optional<OggPageIndex::Page> page = cursor >= origin + kPreroll ? packets.getIndex().find(cursor - kPreroll) : std::nullopt;
    const bool ahead = cursor >= position && (!page || page->frames <= position);

    // Decoding goes back to the first page for a frame before every page that it can start after, and also when the page belongs to another sound, as in files joined one after another.
    if (!ahead && (!page || !resume(*page))) {
        rewind();
    }

    return moveTo(cursor);
}

void OpusStream::rewind() {
    opus_multistream_decoder_ctl(opus.get(), OPUS_RESET_STATE);
    packets.restart(firstPage);
    position = origin;
    decodedFrames = 0;
    decodedTaken = 0;
}

// Starts decoding after a page, and tells whether the stream has it.
bool OpusStream::resume(const OggPageIndex::Page& page) {
    if (!packets.restartAfter(page.offset)) {
        return false;
    }

    opus_multistream_decoder_ctl(opus.get(), OPUS_RESET_STATE);
    position = page.frames;
    decodedFrames = 0;
    decodedTaken = 0;
    return true;
}

// Decodes and drops the frames before a granule position, and tells whether the file held them all.
bool OpusStream::moveTo(std::uint64_t granule) {
    while (position < granule) {
        if (decodedTaken == decodedFrames && !decode()) {
            return false;
        }

        const auto count = static_cast<std::size_t>(std::min<std::uint64_t>(granule - position, decodedFrames - decodedTaken));
        decodedTaken += count;
        position += count;
    }

    return true;
}

// Decodes packets until one gives frames, and tells whether one did before the file ended. The granule position of the last page counts the frames of the sound, so the frames past it only fill the last packet.
bool OpusStream::decode() {
    while (packets.read()) {
        const std::span<const std::uint8_t> packet = packets.getPacket();
        const int frames = packet.empty() ? OPUS_INVALID_PACKET : opus_multistream_decode_float(opus.get(), packet.data(), static_cast<opus_int32>(packet.size()), decoded.data(), static_cast<int>(kLargestPacket), 0);
        if (frames < 0) {
            throw std::runtime_error("The Ogg Opus file is damaged. Export the sound again, or copy the file again from where it came.");
        }

        std::uint64_t count = static_cast<std::uint64_t>(frames);
        if (packets.getPage().isLast()) {
            count = std::min(count, std::max(packets.getPage().getGranule(), position) - position);
        }

        if (count > 0) {
            decodedFrames = static_cast<std::size_t>(count);
            decodedTaken = 0;
            return true;
        }
    }

    return false;
}

std::uint64_t OpusStream::countFrames(std::span<const std::uint8_t> packet) {
    const int frames = opus_packet_get_nb_samples(packet.data(), static_cast<opus_int32>(packet.size()), static_cast<opus_int32>(kSampleRate));
    return static_cast<std::uint64_t>(std::max(frames, 0));
}

} // namespace haylen::audio
