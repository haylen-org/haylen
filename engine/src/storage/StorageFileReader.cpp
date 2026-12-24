#include "storage/StorageFileReader.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

#include "content/StoreFile.hpp"
#include "haylen/content/Error.hpp"

namespace haylen::storage {

StorageFileReader::StorageFileReader(const std::filesystem::path& file, std::string storagePath) : name(std::move(storagePath)) {
    try {
        stored = std::make_unique<content::StoreFile>(file, content::StoreFile::Mode::Read);
        size = stored->getSize();
    } catch (const content::Error&) {
        throw std::runtime_error(std::format("The storage file \"{}\" could not be opened.", name));
    }
}

StorageFileReader::~StorageFileReader() = default;

std::size_t StorageFileReader::read(std::uint64_t offset, std::span<std::uint8_t> target) {
    if (offset >= size) {
        return 0;
    }

    const std::span<std::uint8_t> wanted = target.first(static_cast<std::size_t>(std::min<std::uint64_t>(target.size(), size - offset)));
    try {
        stored->readAt(offset, wanted);
    } catch (const content::Error&) {
        throw std::runtime_error(std::format("The storage file \"{}\" became shorter while it was read. Write it through \"haylen.storage\", which puts a whole new file in its place and leaves the one that is read as it was.", name));
    }

    return wanted.size();
}

} // namespace haylen::storage
