#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/audio/HrtfSet.hpp"

namespace haylen::content {
class BinaryReader;
} // namespace haylen::content

namespace haylen::audio {

// The `.hrtf` format of the responses of the ears of a head, in little-endian order: the magic `HRTF`, the version, the sample rate, the length of a response and the count of directions as 32-bit integers, then for each direction its azimuth and elevation in radians and the samples of the left and then the right ear as 32-bit floats. Its bytes may be hostile, so the reader checks every count against the bytes that remain before it allocates and hands the responses to `HrtfSet`, which refuses a value that is not finite or a silent response, and fails with the sentence that the file is damaged or was not made by this version of Haylen.
class HrtfFile final {
  public:
    static constexpr std::uint32_t kMagic = 0x46545248;
    static constexpr std::uint32_t kVersion = 1;

    // Throws `content::Error` that names the file for bytes that break any rule of the format.
    [[nodiscard]] static HrtfSet decode(std::span<const std::uint8_t> bytes, std::string_view file);

    // Writes the responses as they are, which `HrtfSet` checked, so decoding the bytes gives the same set.
    [[nodiscard]] static std::vector<std::byte> encode(std::uint32_t sampleRate, std::span<const HrtfSet::Response> responses);

  private:
    [[nodiscard]] static std::string getSubject(std::string_view file);
    [[nodiscard]] static float readFloat(content::BinaryReader& reader);
    [[nodiscard]] static std::size_t readCount(content::BinaryReader& reader, std::size_t maximum);
    static void writeWord(std::vector<std::byte>& bytes, std::uint32_t value);
};

} // namespace haylen::audio
