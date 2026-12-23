#include "io/RecordingPackage.hpp"

#include <algorithm>

namespace haylen::io {

std::unique_ptr<PackageReader> RecordingPackage::openReader(std::string_view path) const {
    expect(path);
    return source.openReader(path);
}

void RecordingPackage::expect(std::string_view path) const {
    const std::scoped_lock lock(mutex);
    if (std::ranges::find(files, path) == files.end()) {
        files.emplace_back(path);
    }
}

std::vector<std::string> RecordingPackage::getFiles() const {
    const std::scoped_lock lock(mutex);
    return files;
}

} // namespace haylen::io
