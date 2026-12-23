#pragma once

#include <string_view>

#include "haylen/core/Json.hpp"

namespace haylen::storage {

// Reads the JSON text that user storage exchanges with plugins.
class StoredJson final {
  public:
    // Reads JSON text that a plugin hands the storage, and throws `std::invalid_argument` with a sentence that starts with the subject and names the line and the column of the mistake.
    [[nodiscard]] static core::Json parse(std::string_view text, std::string_view subject);
};

} // namespace haylen::storage
