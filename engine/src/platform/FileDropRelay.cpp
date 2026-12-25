#include "platform/FileDropRelay.hpp"

#include <filesystem>
#include <utility>

namespace haylen::platform {

// A path of Windows takes the forward slashes of the paths of the files that open the app.
void FileDropRelay::receive(Drop drop) {
    for (std::string& path : drop.paths) {
        const std::u8string generic = std::filesystem::path(std::u8string(path.begin(), path.end())).generic_u8string();
        path.assign(generic.begin(), generic.end());
    }

    const std::scoped_lock lock(mutex);
    drops.push_back(std::move(drop));
}

std::vector<FileDropRelay::Drop> FileDropRelay::take() {
    const std::scoped_lock lock(mutex);
    return std::exchange(drops, {});
}

} // namespace haylen::platform
