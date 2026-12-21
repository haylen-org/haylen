#pragma once

#include <optional>

#include "haylen/platform/SystemFont.hpp"

namespace haylen::platform::windows {

// Finds the faces of the system that draw characters through the font fallback of DirectWrite, in the language of the person, and names each face by its file and its index in the file.
class Fonts final {
  public:
    [[nodiscard]] static std::optional<SystemFont> find(char32_t codePoint);
};

} // namespace haylen::platform::windows
