#include "3d/graphics/SpzReader3D.hpp"

#include <zlib.h>
#include <zstd.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <limits>
#include <memory>
#include <new>
#include <stdexcept>

#include "math/HalfFloat.hpp"

namespace haylen::graphics3d {

SplatData3D SpzReader3D::read(std::span<const std::uint8_t> bytes, std::string_view file, SplatData3D::Axes axes) {
    SpzReader3D reader(bytes, file);
    const bool gzip = bytes.size() > 1 && bytes[0] == 0x1FU && bytes[1] == 0x8BU;
    if (gzip) {
        reader.readGzip();
    } else {
        reader.readZstd();
    }

    return reader.decode(axes);
}

SpzReader3D::SpzReader3D(std::span<const std::uint8_t> source, std::string_view name) noexcept : bytes(source), file(name) {}

// The header and every kind of value lie one after another in one stream of gzip, which ends right after them unless the header tells of extensions, whose data this reader leaves alone.
void SpzReader3D::readGzip() {
    if (bytes.size() > std::numeric_limits<uInt>::max()) {
        fail();
    }

    z_stream state{};
    if (inflateInit2(&state, 16 + MAX_WBITS) != Z_OK) {
        throw std::bad_alloc();
    }

    const std::unique_ptr<z_stream, decltype(&inflateEnd)> stream(&state, &inflateEnd);
    stream->next_in = const_cast<Bytef*>(bytes.data());
    stream->avail_in = static_cast<uInt>(bytes.size());

    std::array<std::uint8_t, kGzipHeaderSize> head{};
    // clang-format off
    const auto inflateInto = [&stream](std::span<std::uint8_t> plain) {
        stream->next_out = plain.data();
        stream->avail_out = static_cast<uInt>(plain.size());
        const int status = ::inflate(stream.get(), Z_NO_FLUSH);
        return (status == Z_OK || status == Z_STREAM_END) && stream->avail_out == 0;
    };
    // clang-format on
    if (!inflateInto(head)) {
        fail();
    }

    content::BinaryReader reader(head, content::Error::Code::UnsupportedFormat, file);
    if (reader.read<std::uint32_t>() != kMagic) {
        fail();
    }

    header.version = reader.read<std::uint32_t>();
    if (header.version == 0 || header.version >= kFirstZstdVersion) {
        fail();
    }

    readCounts(reader);
    for (const std::span<std::uint8_t> plain : makeStreams()) {
        if (!inflateInto(plain)) {
            fail();
        }
    }

    if (header.extended) {
        return;
    }

    std::uint8_t past = 0;
    stream->next_out = &past;
    stream->avail_out = 1;
    if (::inflate(stream.get(), Z_FINISH) != Z_STREAM_END || stream->avail_out == 0) {
        fail();
    }
}

// The header is plain, and a table names the compressed and the plain size of each stream, which follow the table and fill the rest of the file. The records of extensions between the header and the table and their data after the last stream, which Zstandard skips, are left alone.
void SpzReader3D::readZstd() {
    if (bytes.size() < kZstdHeaderSize) {
        fail();
    }

    content::BinaryReader reader(bytes, content::Error::Code::UnsupportedFormat, file);
    if (reader.read<std::uint32_t>() != kMagic) {
        fail();
    }

    header.version = reader.read<std::uint32_t>();
    if (header.version != kFirstZstdVersion) {
        fail();
    }

    readCounts(reader);
    const std::size_t held = reader.read<std::uint8_t>();
    const std::size_t table = reader.read<std::uint32_t>();
    if (table < kZstdHeaderSize || table > bytes.size() || (bytes.size() - table) / kStreamEntrySize < held) {
        fail();
    }

    reader.skip(table - reader.getPosition());
    const std::vector<std::span<std::uint8_t>> plains = makeStreams();
    if (held != plains.size()) {
        fail();
    }

    std::span<const std::uint8_t> rest = bytes.subspan(table + held * kStreamEntrySize);
    for (const std::span<std::uint8_t> plain : plains) {
        const auto compressed = reader.read<std::uint64_t>();
        const auto size = reader.read<std::uint64_t>();
        if (compressed > rest.size() || size != plain.size()) {
            fail();
        }

        const std::span<const std::uint8_t> frame = rest.first(static_cast<std::size_t>(compressed));
        if (ZSTD_decompress(plain.data(), plain.size(), frame.data(), frame.size()) != plain.size()) {
            fail();
        }

        rest = rest.subspan(frame.size());
    }

    if (!rest.empty()) {
        fail();
    }
}

void SpzReader3D::readCounts(content::BinaryReader& reader) {
    header.count = reader.read<std::uint32_t>();
    header.degree = reader.read<std::uint8_t>();
    header.fractionalBits = reader.read<std::uint8_t>();
    header.extended = (reader.read<std::uint8_t>() & kExtendedFlag) != 0;
    if (header.count == 0 || header.degree > SplatData3D::kMaxDegree || header.fractionalBits > kMaxFractionalBits) {
        fail();
    }

    // A splat takes a byte for its opacity and three for its color and for its scale besides its center, its rotation and its higher harmonics.
    const std::size_t splatSize = getCenterSize() + 7 + getRotationSize() + (SplatData3D::getCoefficientCount(header.degree) - 1) * 3;
    if (std::uint64_t{header.count} * splatSize > std::uint64_t{bytes.size()} * kMaxRatio) {
        fail();
    }

    if (header.count > SplatData3D::kMaxSplats) {
        throw std::runtime_error(std::format("The splats of \"{}\" are {}, past the {} of one cloud. Split them into smaller files.", file, header.count, SplatData3D::kMaxSplats));
    }
}

std::size_t SpzReader3D::getCenterSize() const noexcept {
    return header.version == kHalfFloatVersion ? 6 : 9;
}

std::size_t SpzReader3D::getRotationSize() const noexcept {
    return header.version < kFirstSmallestThreeVersion ? 3 : 4;
}

std::vector<std::span<std::uint8_t>> SpzReader3D::makeStreams() {
    const std::size_t higher = SplatData3D::getCoefficientCount(header.degree) - 1;
    streams.positions.resize(header.count * getCenterSize());
    streams.opacities.resize(header.count);
    streams.colors.resize(header.count * 3);
    streams.scales.resize(header.count * 3);
    streams.rotations.resize(header.count * getRotationSize());
    streams.harmonics.resize(header.count * higher * 3);

    std::vector<std::span<std::uint8_t>> made{streams.positions, streams.opacities, streams.colors, streams.scales, streams.rotations};
    if (!streams.harmonics.empty()) {
        made.emplace_back(streams.harmonics);
    }

    return made;
}

// The first harmonic of a splat reaches from about -3.3 to 3.3 in the steps of a byte, its higher ones from -1 to 1 and the logarithm of its scale from -10 to 6.
SplatData3D SpzReader3D::decode(SplatData3D::Axes axes) const {
    constexpr float kFirstHarmonicReach = 0.15F;
    const bool turned = axes == SplatData3D::Axes::LeftUpFront;
    const std::size_t coefficients = SplatData3D::getCoefficientCount(header.degree);
    SplatData3D cloud;
    cloud.degree = header.degree;
    cloud.positions.reserve(header.count);
    cloud.rotations.reserve(header.count);
    cloud.scales.reserve(header.count);
    cloud.opacities.reserve(header.count);
    cloud.harmonics.reserve(header.count * coefficients);
    for (std::size_t splat = 0; splat < header.count; ++splat) {
        const math::Vec3 position = decodePosition(splat);
        const math::Quat rotation = decodeRotation(splat);
        cloud.positions.push_back(turned ? math::Vec3{-position.x, position.y, -position.z} : position);
        cloud.rotations.push_back(turned ? math::Quat{.x = -rotation.x, .y = rotation.y, .z = -rotation.z, .w = rotation.w} : rotation);
        cloud.opacities.push_back(static_cast<float>(streams.opacities[splat]) / 255.0F);

        const std::span<const std::uint8_t> scale = std::span(streams.scales).subspan(splat * 3, 3);
        const auto toScale = [](std::uint8_t value) { return std::exp(static_cast<float>(value) / 16.0F - 10.0F); };
        cloud.scales.push_back({toScale(scale[0]), toScale(scale[1]), toScale(scale[2])});

        const std::span<const std::uint8_t> color = std::span(streams.colors).subspan(splat * 3, 3);
        const auto toFirst = [](std::uint8_t value) { return (static_cast<float>(value) / 255.0F - 0.5F) / kFirstHarmonicReach; };
        cloud.harmonics.push_back({toFirst(color[0]), toFirst(color[1]), toFirst(color[2])});

        std::size_t place = splat * (coefficients - 1) * 3;
        const auto toHigher = [](std::uint8_t value) { return (static_cast<float>(value) - 128.0F) / 128.0F; };
        for (int level = 1; level <= header.degree; ++level) {
            for (int coefficient = 0; coefficient <= level * 2; ++coefficient) {
                const math::Vec3 value{toHigher(streams.harmonics[place]), toHigher(streams.harmonics[place + 1]), toHigher(streams.harmonics[place + 2])};
                cloud.harmonics.push_back(turned && isTurned(level, coefficient) ? value * -1.0F : value);
                place += 3;
            }
        }
    }

    return cloud;
}

// A coordinate takes a half float in the first version and a fixed point number of 24 bits in the later ones.
math::Vec3 SpzReader3D::decodePosition(std::size_t splat) const {
    std::array<float, 3> position{};
    for (std::size_t axis = 0; axis < position.size(); ++axis) {
        if (header.version == kHalfFloatVersion) {
            const std::uint8_t* source = streams.positions.data() + (splat * 3 + axis) * 2;
            const auto bits = static_cast<std::uint16_t>(source[0] | (source[1] << 8U));
            if ((bits & 0x7C00U) == 0x7C00U) {
                fail();
            }

            position[axis] = math::HalfFloat::toFloat(bits);
            continue;
        }

        const std::uint8_t* source = streams.positions.data() + (splat * 3 + axis) * 3;
        const std::uint32_t bits = source[0] | (std::uint32_t{source[1]} << 8U) | (std::uint32_t{source[2]} << 16U);
        const std::int32_t value = static_cast<std::int32_t>(bits << 8U) / 256;
        position[axis] = std::ldexp(static_cast<float>(value), -header.fractionalBits);
    }

    return {position[0], position[1], position[2]};
}

math::Quat SpzReader3D::decodeRotation(std::size_t splat) const noexcept {
    return header.version < kFirstSmallestThreeVersion ? decodeFirstThree(streams.rotations.data() + splat * 3) : decodeSmallestThree(streams.rotations.data() + splat * 4);
}

// The first three numbers of a unit quaternion give the fourth, which is 0 where the steps of the bytes take them past the length of 1.
math::Quat SpzReader3D::decodeFirstThree(const std::uint8_t* source) noexcept {
    const auto toShare = [](std::uint8_t value) { return static_cast<float>(value) / 127.5F - 1.0F; };
    math::Quat rotation{.x = toShare(source[0]), .y = toShare(source[1]), .z = toShare(source[2]), .w = 0.0F};
    rotation.w = std::sqrt(std::max(0.0F, 1.0F - rotation.getLengthSquared()));
    return rotation;
}

// The two highest bits name the largest number, which the others give, and each of the others takes a sign and nine bits of its share of the most that a number beside a larger one reaches, the last one lowest.
math::Quat SpzReader3D::decodeSmallestThree(const std::uint8_t* source) noexcept {
    constexpr float kMostBesideLarger = 0.70710678118654752F;
    constexpr std::uint32_t kShare = 511;
    std::uint32_t bits = source[0] | (std::uint32_t{source[1]} << 8U) | (std::uint32_t{source[2]} << 16U) | (std::uint32_t{source[3]} << 24U);
    const std::size_t largest = bits >> 30U;
    std::array<float, 4> values{};
    float squares = 0.0F;
    for (std::size_t step = values.size(); step > 0; --step) {
        const std::size_t index = step - 1;
        if (index == largest) {
            continue;
        }

        const float share = static_cast<float>(bits & kShare) / static_cast<float>(kShare) * kMostBesideLarger;
        values[index] = (bits & (kShare + 1)) != 0 ? -share : share;
        squares += share * share;
        bits >>= 10U;
    }

    values[largest] = std::sqrt(std::max(0.0F, 1.0F - squares));
    return {.x = values[0], .y = values[1], .z = values[2], .w = values[3]};
}

// The coefficients of a degree run from the order below 0 as far as the degree to the order above 0 as far. Half a turn around `y` turns the signs of `x` and `z`, which leaves the even harmonics of the orders from 0 up and the odd ones of the orders below 0 as they are.
bool SpzReader3D::isTurned(int degree, int coefficient) noexcept {
    const bool below = coefficient < degree;
    return degree % 2 == 0 ? below : !below;
}

void SpzReader3D::fail() const {
    throw std::runtime_error(std::format("The splats of \"{}\" are damaged or in a version of SPZ that Haylen does not read. Export them again from the tool that made them.", file));
}

} // namespace haylen::graphics3d
