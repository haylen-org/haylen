#pragma once

#include <filesystem>

namespace haylen::platform::headless {

// The folder under the temporary directory of the system where the headless player keeps the user data of its apps. Every person of a machine has one of their own, which nobody else opens.
class DataFolder final {
  public:
    DataFolder() = delete;

    // Makes the folder unless it is there and returns its path. Throws `std::runtime_error` with a sentence that names the folder when the system does not make it or when it belongs to somebody else.
    [[nodiscard]] static std::filesystem::path open();
};

} // namespace haylen::platform::headless
