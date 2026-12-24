#include "io/DirectoryPackage.hpp"

#include <algorithm>
#include <stdexcept>
#include <system_error>
#include <utility>

#include "haylen/io/Path.hpp"
#include "io/FileReader.hpp"

namespace haylen::io {

DirectoryPackage::DirectoryPackage(std::filesystem::path folder, std::string packageLocation, Links allowedLinks) : root(std::move(folder)), name(root.filename().generic_string()), location(std::move(packageLocation)) {
    if (allowedLinks == Links::Inside) {
        bounds.emplace(root);
    }
}

void DirectoryPackage::requireInside(const std::filesystem::path& file, const std::string& entry) const {
    if (bounds && !bounds->holds(file)) {
        throw std::runtime_error("The package file \"" + name + "/" + entry + "\" is a link that leads out of the folder of its package, which the app does not follow. Put the file itself into the folder.");
    }
}

bool DirectoryPackage::exists(std::string_view path) const {
    const std::filesystem::path file = root / Path::normalize(path);
    std::error_code error;
    return std::filesystem::is_regular_file(file, error) && (!bounds || bounds->holds(file));
}

std::uint64_t DirectoryPackage::getFileSize(std::string_view path) const {
    const std::string entry = Path::normalize(path);
    const std::filesystem::path file = root / entry;
    std::error_code error;
    if (!std::filesystem::is_regular_file(file, error)) {
        throw std::runtime_error("The package file \"" + name + "/" + entry + "\" was not found.");
    }

    requireInside(file, entry);
    return std::filesystem::file_size(file);
}

std::unique_ptr<PackageReader> DirectoryPackage::openReader(std::string_view path) const {
    const std::string entry = Path::normalize(path);
    const std::filesystem::path file = root / entry;
    requireInside(file, entry);
    return std::make_unique<FileReader>(file, name + "/" + entry);
}

std::vector<std::string> DirectoryPackage::list(std::string_view directory) const {
    const std::string relative = Path::normalize(directory);
    const std::filesystem::path start = root / relative;
    std::vector<std::string> files;

    std::error_code error;
    if (!std::filesystem::is_directory(start, error) || (bounds && !bounds->holds(start))) {
        return files;
    }

    // A folder that cannot be read fails the listing, so no caller mistakes a part of the files for all of them. The links to folders of a package from someone else stay closed, since they could lead in circles.
    const auto options = bounds ? std::filesystem::directory_options::none : std::filesystem::directory_options::follow_directory_symlink;
    for (auto iterator = std::filesystem::recursive_directory_iterator(start, options, error); !error && iterator != std::filesystem::recursive_directory_iterator(); iterator.increment(error)) {
        std::error_code status;
        if (iterator->is_regular_file(status) && (!bounds || bounds->holds(iterator->path()))) {
            files.push_back(iterator->path().lexically_relative(root).generic_string());
        }
    }

    if (error) {
        throw std::runtime_error("The package folder \"" + (relative.empty() ? name : name + "/" + relative) + "\" could not be listed, and the file system reported \"" + error.message() + "\".");
    }

    std::sort(files.begin(), files.end());
    return files;
}

} // namespace haylen::io
