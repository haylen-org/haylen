#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "audio/OggPacketReader.hpp"
#include "haylen/audio/Decoder.hpp"

struct OpusMSDecoder;

namespace haylen::audio {

// An Ogg Opus file that it decodes at 48000 hertz, the rate that every Opus file plays at, with the gain that its header names. It leaves out the frames that the encoder put before the sound, the pre-skip, and those that fill the last packet after it, so a file holds exactly the frames that were encoded and loops without a seam. A seek starts decoding at a page that ends early enough before the frame for the decoder to settle.
class OpusStream final : public Decoder::Stream {
  public:
    static constexpr std::uint32_t kSampleRate = 48000;

    // Tells whether the first page of a file holds the identification header of Opus.
    [[nodiscard]] static bool isOpus(io::PackageReader& reader);

    // Reads the headers of the file, and throws `std::runtime_error` when they are not valid Opus headers.
    explicit OpusStream(std::shared_ptr<io::PackageReader> value);
    ~OpusStream() override;

    [[nodiscard]] std::uint32_t getChannels() const noexcept override {
        return channels;
    }
    [[nodiscard]] std::uint32_t getSampleRate() const noexcept override {
        return kSampleRate;
    }

    // Returns the frames of the file, or 0 when its end holds no page that tells them or belongs to another sound that follows the first one.
    [[nodiscard]] std::uint64_t getLength() override;

    [[nodiscard]] std::uint64_t read(std::span<float> target) override;
    bool seek(std::uint64_t frame) override;
    [[nodiscard]] bool isWaiting() noexcept override {
        return packets.isWaiting();
    }

  private:
    struct Closer {
        void operator()(OpusMSDecoder* value) const noexcept;
    };

    // The first packet of an Ogg Opus file, its identification header, starts with these bytes.
    static constexpr std::array<std::uint8_t, 8> kIdentification{'O', 'p', 'u', 's', 'H', 'e', 'a', 'd'};
    static constexpr std::size_t kHeaderSize = 19;

    // The granule positions of Opus are whole numbers of 64 bits with a sign.
    static constexpr std::uint64_t kLargestFrames = 0x7FFFFFFFFFFFFFFF;

    // The frames of the longest packet, 120 milliseconds.
    static constexpr std::size_t kLargestPacket = 5760;

    // The decoder carries a trace of the sound before a frame, which halves about every 20 milliseconds, so after a start 400 milliseconds before the frame its samples differ from a decoding of the whole file by less than those of 16 bits can tell. The 80 milliseconds that the format asks for leave a difference that a loop could make heard.
    static constexpr std::uint64_t kPreroll = 19200;

    void open();
    void readHeader(std::span<const std::uint8_t> header);
    void findOrigin();
    void rewind();
    [[nodiscard]] bool resume(const OggPageIndex::Page& page);
    [[nodiscard]] bool moveTo(std::uint64_t granule);
    [[nodiscard]] bool decode();
    [[nodiscard]] static std::uint64_t countFrames(std::span<const std::uint8_t> packet);

    OggPacketReader packets;
    std::unique_ptr<OpusMSDecoder, Closer> opus;
    std::uint32_t channels = 0;

    // Places in the file count in granule positions, the frames from the start of the stream with the pre-skip. The first packet starts at the origin, which is past zero in a file cut out of a longer stream, and the sound starts after the pre-skip.
    std::uint64_t firstPage = 0;
    std::uint64_t origin = 0;
    std::uint64_t start = 0;

    // The frames of the packet decoded last, the granule position of the next frame that comes out of it and the one that the next read starts at.
    std::vector<float> decoded;
    std::size_t decodedFrames = 0;
    std::size_t decodedTaken = 0;
    std::uint64_t position = 0;
    std::uint64_t cursor = 0;
};

} // namespace haylen::audio
