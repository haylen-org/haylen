#pragma once

#include <filesystem>
#include <memory>
#include <optional>

#include "haylen/io/Package.hpp"

namespace haylen::platform {

// The folder `licenses` with the notices of the app on the systems that keep an app in a folder: next to the executable of a built app, or in `share/haylen/licenses` of the SDK next to the folder `bin` of its players, which carry everything that the SDK links.
class NoticesFolder final {
  public:
    NoticesFolder() = delete;

    // Opens the folder of the executable that runs. Throws `std::runtime_error` with a sentence that says what to do when the app holds none.
    [[nodiscard]] static std::shared_ptr<io::Package> open();

    // The folder of an executable in `folder`, or nothing when neither the app nor an SDK keeps one there.
    [[nodiscard]] static std::optional<std::filesystem::path> find(const std::filesystem::path& folder);
};

} // namespace haylen::platform
