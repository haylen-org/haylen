#include "platform/SystemFontReader.hpp"

#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace haylen::platform {

std::vector<std::uint8_t> SystemFontReader::read(const SystemFont& font) {
    std::ifstream stream(font.file, std::ios::binary);
    if (!stream) {
        throw std::runtime_error("The system font \"" + font.file.string() + "\" cannot be read.");
    }

    return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}

} // namespace haylen::platform
