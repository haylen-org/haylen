#include "io/FolderPackage.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/io/PackageReader.hpp"
#include "haylen/io/Path.hpp"

namespace haylen::io {

FolderPackage::FolderPackage(std::shared_ptr<const Package> source, std::string shownFolder) : package(std::move(source)), folder(std::move(shownFolder)) {}

std::string FolderPackage::locate(std::string_view path) const {
    std::string entry = Path::normalize(path);
    if (!Path::isInside(entry, folder)) {
        throw std::runtime_error(std::format("The package file \"{}/{}\" was not found.", getName(), entry));
    }

    return entry;
}

bool FolderPackage::exists(std::string_view path) const {
    const std::string entry = Path::normalize(path);
    return Path::isInside(entry, folder) && package->exists(entry);
}

std::uint64_t FolderPackage::getFileSize(std::string_view path) const {
    return package->getFileSize(locate(path));
}

std::unique_ptr<PackageReader> FolderPackage::openReader(std::string_view path) const {
    return package->openReader(locate(path));
}

std::vector<std::string> FolderPackage::list(std::string_view directory) const {
    const std::string start = Path::normalize(directory);
    if (Path::isInside(start, folder)) {
        return package->list(start);
    }

    return Path::isInside(folder, start) ? package->list(folder) : std::vector<std::string>();
}

} // namespace haylen::io
