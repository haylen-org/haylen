#include "platform/FileDropRelay.hpp"

#include <filesystem>
#include <utility>

namespace haylen::platform {

// A path of Windows takes the forward slashes of the paths of the files that open the app.
void FileDropRelay::receive(News entry) {
    for (std::string& path : entry.drop.paths) {
        const std::u8string generic = std::filesystem::path(std::u8string(path.begin(), path.end())).generic_u8string();
        path.assign(generic.begin(), generic.end());
    }

    const std::scoped_lock lock(mutex);
    const bool moves = entry.kind == News::Kind::Moved && !news.empty() && news.back().kind == News::Kind::Moved;
    if (moves) {
        news.back() = std::move(entry);
        return;
    }

    news.push_back(std::move(entry));
}

std::vector<FileDropRelay::News> FileDropRelay::take() {
    const std::scoped_lock lock(mutex);
    return std::exchange(news, {});
}

} // namespace haylen::platform
