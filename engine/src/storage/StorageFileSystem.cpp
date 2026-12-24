#include "storage/StorageFileSystem.hpp"

#include <algorithm>
#include <cctype>
#include <format>
#include <memory>
#include <stdexcept>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/io/PackageClient.hpp"
#include "haylen/io/PackageReader.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/storage/UserStorage.hpp"
#include "io/LentPackageReader.hpp"

namespace haylen::storage {

// The receiver owns the file system from here on and ends it with `release`.
io::PackageClient StorageFileSystem::lend(const UserStorage& storage) {
    std::unique_ptr<StorageFileSystem> lent(new StorageFileSystem(storage));
    return lent.release()->getClient();
}

void StorageFileSystem::release() noexcept {
    delete this;
}

bool StorageFileSystem::holdsEscapedSlash(std::string_view path) {
    // clang-format off
    return std::ranges::any_of(kEscapedSlashes, [path](std::string_view escaped) {
        return !std::ranges::search(path, escaped, {}, [](char letter) { return static_cast<char>(std::tolower(static_cast<unsigned char>(letter))); }).empty();
    });
    // clang-format on
}

// The storage reads an address as it is and decodes nothing, so an escaped slash names no folder and is refused instead of taken for the name of a file.
std::string StorageFileSystem::locate(std::string_view address) {
    const std::string_view path = address.substr(kPrefix.size());
    if (holdsEscapedSlash(path)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The address \"{}\" holds an escaped slash. Write the path in the storage with plain slashes, such as \"storage://podcasts/12.mp3\".", address));
    }

    try {
        return io::Path::normalize(path);
    } catch (const std::invalid_argument&) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The address \"{}\" leaves the storage of the app. Name a file by its path inside the storage, such as \"storage://podcasts/12.mp3\".", address));
    }
}

io::FolderBounds StorageFileSystem::getBounds() const {
    return io::FolderBounds(files.getRoot());
}

std::string StorageFileSystem::requireFile(std::string_view address) const {
    const std::string path = locate(address);
    if (path.empty() || !files.exists(path)) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The storage of the app holds no file at the address \"{}\".", address));
    }

    if (!getBounds().holds(files.getRoot() / path)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The address \"{}\" names a link that leads out of the storage of the app. Copy the file into the storage.", address));
    }

    return path;
}

void StorageFileSystem::list(std::string_view directory, HaylenSink sink) {
    const std::vector<std::string> paths = files.list(locate(directory));
    if (paths.empty()) {
        return;
    }

    const io::FolderBounds bounds = getBounds();
    for (const std::string& path : paths) {
        if (!bounds.holds(files.getRoot() / path)) {
            continue;
        }

        const std::string address = std::string(kPrefix) + path;
        const HaylenIoPackageFile item = io::PackageClient::File::toC({.path = address});
        sink.write(sink.user, &item);
    }
}

bool StorageFileSystem::exists(std::string_view path) {
    const std::string located = locate(path);
    return !located.empty() && files.exists(located) && getBounds().holds(files.getRoot() / located);
}

std::uint64_t StorageFileSystem::getSize(std::string_view path) {
    return files.openReader(requireFile(path))->getSize();
}

io::PackageReaderClient StorageFileSystem::open(std::string_view path) {
    return io::LentPackageReader::lend(files.openReader(requireFile(path)));
}

} // namespace haylen::storage
