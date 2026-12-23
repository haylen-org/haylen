#include "support/SpzFiles.hpp"

#include <zlib.h>
#include <zstd.h>

#include <cstddef>
#include <stdexcept>

namespace haylen::test {

SpzFiles::File SpzFiles::two(std::uint32_t version) {
    File file{.version = version, .count = 2, .degree = 1};
    if (version == 1) {
        // The half floats of 1, 2, 3, -0.5, 0 and 0.25.
        for (const std::uint32_t half : {0x3C00U, 0x4000U, 0x4200U, 0xB800U, 0x0000U, 0x3400U}) {
            append(file.positions, half, 2);
        }
    } else {
        for (const std::int32_t fixed : {4096, 8192, 12288, -2048, 0, 1024}) {
            append(file.positions, static_cast<std::uint32_t>(fixed), 3);
        }
    }

    file.opacities = {255, 51};
    file.colors = {255, 0, 51, 0, 0, 0};
    file.scales = {160, 160, 160, 144, 144, 144};
    if (version < 3) {
        file.rotations = {128, 128, 128, 128, 218, 128};
    } else {
        // The largest number of both rotations is the last one, and `y` of the second takes all of its share.
        append(file.rotations, 3U << 30U, 4);
        append(file.rotations, (3U << 30U) | (511U << 10U), 4);
    }

    file.harmonics = {192, 128, 128, 128, 192, 128, 128, 128, 192, 128, 128, 128, 128, 128, 128, 128, 128, 128};
    return file;
}

std::vector<std::uint8_t> SpzFiles::write(const File& file) {
    std::vector<std::uint8_t> bytes;
    append(bytes, 0x5053474EU, 4);
    append(bytes, file.version, 4);
    append(bytes, file.count, 4);
    append(bytes, file.degree, 1);
    append(bytes, file.fractionalBits, 1);
    append(bytes, file.flags, 1);
    const std::vector<std::span<const std::uint8_t>> streams = getStreams(file);
    if (file.version < 4) {
        append(bytes, 0, 1);
        for (const std::span<const std::uint8_t> stream : streams) {
            append(bytes, stream);
        }

        return gzip(bytes);
    }

    append(bytes, streams.size(), 1);
    append(bytes, 32, 4);
    append(bytes, 0, 8);
    append(bytes, 0, 4);
    std::vector<std::uint8_t> frames;
    for (const std::span<const std::uint8_t> stream : streams) {
        const std::vector<std::uint8_t> frame = zstd(stream);
        append(bytes, frame.size(), 8);
        append(bytes, stream.size(), 8);
        append(frames, frame);
    }

    append(bytes, frames);
    return bytes;
}

std::vector<std::uint8_t> SpzFiles::gzip(std::span<const std::uint8_t> plain) {
    z_stream stream{};
    if (deflateInit2(&stream, Z_BEST_COMPRESSION, Z_DEFLATED, 16 + MAX_WBITS, 8, Z_DEFAULT_STRATEGY) != Z_OK) {
        throw std::runtime_error("The gzip of a test does not start.");
    }

    std::vector<std::uint8_t> bytes(deflateBound(&stream, static_cast<uLong>(plain.size())));
    stream.next_in = const_cast<Bytef*>(plain.data());
    stream.avail_in = static_cast<uInt>(plain.size());
    stream.next_out = bytes.data();
    stream.avail_out = static_cast<uInt>(bytes.size());
    const int status = deflate(&stream, Z_FINISH);
    bytes.resize(bytes.size() - stream.avail_out);
    deflateEnd(&stream);
    if (status != Z_STREAM_END) {
        throw std::runtime_error("The gzip of a test does not finish.");
    }

    return bytes;
}

std::vector<std::uint8_t> SpzFiles::zstd(std::span<const std::uint8_t> plain) {
    std::vector<std::uint8_t> bytes(ZSTD_compressBound(plain.size()));
    const std::size_t size = ZSTD_compress(bytes.data(), bytes.size(), plain.data(), plain.size(), ZSTD_CLEVEL_DEFAULT);
    if (ZSTD_isError(size) != 0) {
        throw std::runtime_error("The frame of a test does not compress.");
    }

    bytes.resize(size);
    return bytes;
}

std::vector<std::span<const std::uint8_t>> SpzFiles::getStreams(const File& file) {
    std::vector<std::span<const std::uint8_t>> streams{file.positions, file.opacities, file.colors, file.scales, file.rotations};
    if (!file.harmonics.empty()) {
        streams.emplace_back(file.harmonics);
    }

    return streams;
}

void SpzFiles::append(std::vector<std::uint8_t>& bytes, std::uint64_t value, std::size_t size) {
    for (std::size_t index = 0; index < size; ++index) {
        bytes.push_back(static_cast<std::uint8_t>(value >> (index * 8)));
    }
}

void SpzFiles::append(std::vector<std::uint8_t>& bytes, std::span<const std::uint8_t> values) {
    bytes.insert(bytes.end(), values.begin(), values.end());
}

} // namespace haylen::test
