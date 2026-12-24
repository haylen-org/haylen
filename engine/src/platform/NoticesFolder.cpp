#include "platform/NoticesFolder.hpp"

#include <stdexcept>
#include <string>
#include <system_error>

#include "platform/ExecutableFolder.hpp"
#include "platform/LicenseReader.hpp"

namespace haylen::platform {

std::shared_ptr<io::Package> NoticesFolder::open() {
    const std::optional<std::filesystem::path> executable = ExecutableFolder::get();
    const std::optional<std::filesystem::path> folder = executable ? find(*executable) : std::nullopt;
    if (!folder) {
        throw std::runtime_error("This app ships without the notices of its libraries, the folder \"licenses\" that \"haylen app build\" places in every app. Build the app again with it.");
    }

    return io::Package::openDirectory(*folder);
}

std::optional<std::filesystem::path> NoticesFolder::find(const std::filesystem::path& folder) {
    for (const std::filesystem::path& candidate : {folder / "licenses", folder.parent_path() / "share" / "haylen" / "licenses"}) {
        std::error_code error;
        if (std::filesystem::is_regular_file(candidate / LicenseReader::kIndex, error)) {
            return candidate;
        }
    }

    return std::nullopt;
}

} // namespace haylen::platform
