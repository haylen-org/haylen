#pragma once

#include <cstdint>
#include <string>

namespace haylen::debug {

// Writes amounts of memory the way the windows of the debug tools show them, such as `2.7 MB`.
class ByteText final {
  public:
    ByteText() = delete;

    static void append(std::string& text, std::int64_t bytes);
};

} // namespace haylen::debug
