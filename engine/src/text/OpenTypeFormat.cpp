#include "text/OpenTypeFormat.hpp"

#include <utility>

#include "text/FontFile.hpp"

namespace haylen::text {

std::span<const std::string_view> OpenTypeFormat::getExtensions() const noexcept {
    return kExtensions;
}

bool OpenTypeFormat::recognizes(std::span<const std::uint8_t> file) const {
    return FontFile::countFaces(file) > 0;
}

FontFormat::Decoded OpenTypeFormat::decode(std::vector<std::uint8_t> file, unsigned int) const {
    return {.bytes = std::move(file)};
}

} // namespace haylen::text
