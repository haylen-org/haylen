#pragma once

#include <cstdint>
#include <vector>

#include "haylen/platform/SystemFont.hpp"

namespace haylen::platform {

// Reads the font files of the system for the platforms that name the file of a face, Windows, Linux and Android.
class SystemFontReader final {
  public:
    // Reads the whole file of the face, which throws `std::runtime_error` when the system does not let the app read it.
    [[nodiscard]] static std::vector<std::uint8_t> read(const SystemFont& font);
};

} // namespace haylen::platform
