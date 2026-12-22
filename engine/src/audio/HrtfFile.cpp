#include "audio/HrtfFile.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#include "content/format/BinaryReader.hpp"

namespace haylen::audio {

std::string HrtfFile::getSubject(std::string_view file) {
    return "The file of a head \"" + std::string(file) + "\"";
}

float HrtfFile::readFloat(content::BinaryReader& reader) {
    return std::bit_cast<float>(reader.read<std::uint32_t>());
}

std::size_t HrtfFile::readCount(content::BinaryReader& reader, std::size_t maximum) {
    const std::size_t count = reader.read<std::uint32_t>();
    if (count == 0 || count > maximum) {
        reader.fail();
    }

    return count;
}

HrtfSet HrtfFile::decode(std::span<const std::uint8_t> bytes, std::string_view file) {
    content::BinaryReader reader(bytes, content::Error::Code::UnsupportedFormat, getSubject(file));
    if (reader.read<std::uint32_t>() != kMagic || reader.read<std::uint32_t>() != kVersion) {
        reader.fail();
    }

    const std::uint32_t sampleRate = reader.read<std::uint32_t>();
    const std::size_t length = readCount(reader, HrtfSet::kMaxLength);
    const std::size_t count = readCount(reader, HrtfSet::kMaxResponses);

    // Each direction holds its two angles and the two ears, so the file must hold exactly that many floats before the reader allocates any of them.
    const std::size_t floatsPerResponse = 2 + 2 * length;
    if (reader.getRemaining() != count * floatsPerResponse * sizeof(float)) {
        reader.fail();
    }

    std::vector<HrtfSet::Response> responses(count);
    for (HrtfSet::Response& response : responses) {
        response.azimuth = readFloat(reader);
        response.elevation = readFloat(reader);
        response.left.resize(length);
        response.right.resize(length);
        for (float& sample : response.left) {
            sample = readFloat(reader);
        }
        for (float& sample : response.right) {
            sample = readFloat(reader);
        }
    }

    try {
        return HrtfSet(sampleRate, std::move(responses));
    } catch (const std::invalid_argument&) {
        reader.fail();
    }
}

std::vector<std::byte> HrtfFile::encode(std::uint32_t sampleRate, std::span<const HrtfSet::Response> responses) {
    const std::size_t length = responses.empty() ? 0 : responses.front().left.size();
    std::vector<std::byte> bytes;
    bytes.reserve((5 + responses.size() * (2 + 2 * length)) * sizeof(std::uint32_t));
    writeWord(bytes, kMagic);
    writeWord(bytes, kVersion);
    writeWord(bytes, sampleRate);
    writeWord(bytes, static_cast<std::uint32_t>(length));
    writeWord(bytes, static_cast<std::uint32_t>(responses.size()));

    for (const HrtfSet::Response& response : responses) {
        writeWord(bytes, std::bit_cast<std::uint32_t>(response.azimuth));
        writeWord(bytes, std::bit_cast<std::uint32_t>(response.elevation));
        for (const float sample : response.left) {
            writeWord(bytes, std::bit_cast<std::uint32_t>(sample));
        }
        for (const float sample : response.right) {
            writeWord(bytes, std::bit_cast<std::uint32_t>(sample));
        }
    }

    return bytes;
}

void HrtfFile::writeWord(std::vector<std::byte>& bytes, std::uint32_t value) {
    bytes.push_back(static_cast<std::byte>(value & 0xFFU));
    bytes.push_back(static_cast<std::byte>((value >> 8U) & 0xFFU));
    bytes.push_back(static_cast<std::byte>((value >> 16U) & 0xFFU));
    bytes.push_back(static_cast<std::byte>((value >> 24U) & 0xFFU));
}

} // namespace haylen::audio
