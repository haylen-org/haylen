#include "audio/MiniaudioDecoder.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <utility>

#include "audio/MiniaudioStream.hpp"
#include "haylen/io/PackageReader.hpp"

namespace haylen::audio {

bool MiniaudioDecoder::recognizes(io::PackageReader& reader) const {
    std::array<std::uint8_t, 4> header{};
    if (reader.read(0, header) < header.size()) {
        return false;
    }

    const std::string_view tag(reinterpret_cast<const char*>(header.data()), header.size());
    const bool wave = tag == "RIFF" || tag == "RIFX" || tag == "RF64" || tag == "riff";
    const bool flac = tag == "fLaC";
    const bool id3 = tag.starts_with("ID3");
    return wave || flac || id3 || isMpegFrame(header);
}

bool MiniaudioDecoder::isMpegFrame(std::span<const std::uint8_t, 4> header) noexcept {
    const bool sync = header[0] == 0xFFU && (header[1] & 0xE0U) == 0xE0U;
    const bool version = (header[1] & 0x18U) != 0x08U;
    const bool layer = (header[1] & 0x06U) != 0x00U;
    return sync && version && layer;
}

std::unique_ptr<Decoder::Stream> MiniaudioDecoder::open(std::shared_ptr<io::PackageReader> reader) const {
    return std::make_unique<MiniaudioStream>(std::move(reader));
}

} // namespace haylen::audio
