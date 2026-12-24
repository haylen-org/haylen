#pragma once

#include <cstdint>
#include <filesystem>
#include <span>

namespace haylen::tools::model {

// Writes the files that the model tool makes, so nobody ever reads half of one.
class OutputFile final {
  public:
    // Writes the bytes to a temporary file beside `path`, whose folder it makes, which replaces the file there at once. Throws `std::runtime_error` with a sentence that names the file when it cannot be written.
    static void write(const std::filesystem::path& path, std::span<const std::uint8_t> bytes);
};

} // namespace haylen::tools::model
