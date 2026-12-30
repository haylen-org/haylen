#include "content/HpakFileReader.hpp"

#include <algorithm>
#include <exception>
#include <utility>

#include "haylen/content/Error.hpp"
#include "haylen/content/SecureMemory.hpp"

namespace haylen::content {

HpakFileReader::HpakFileReader(std::shared_ptr<const Catalog> fileCatalog, std::shared_ptr<const ShardSet> fileShards, std::shared_ptr<LostChunks> lostChunks, const Catalog::File& catalogFile) : catalog(std::move(fileCatalog)), shards(std::move(fileShards)), lost(std::move(lostChunks)), file(catalogFile) {}

HpakFileReader::~HpakFileReader() {
    SecureMemory::wipe(plain);
}

std::size_t HpakFileReader::read(std::uint64_t offset, std::span<std::uint8_t> target) {
    if (offset >= file.size || target.empty()) {
        return 0;
    }

    const auto count = static_cast<std::size_t>(std::min<std::uint64_t>(target.size(), file.size - offset));
    std::scoped_lock lock(mutex);
    std::size_t filled = 0;
    for (std::uint64_t part = catalog->findPart(file, offset); filled < count; ++part) {
        const Catalog::Part piece = catalog->getPart(part);
        if (cachedPart != part) {
            cachedPart.reset();

            try {
                shards->readChunk(catalog->getChunk(piece.chunk), scratch, plain);
            } catch (Error& error) {
                error.getDetails().path = file.path;
                if (bringBack(offset + filled, offset + count)) {
                    throw Waiting(error.what(), offset + filled);
                }

                throw;
            }

            cachedPart = part;
        }

        const auto begin = static_cast<std::size_t>(offset + filled - piece.offset);
        const std::size_t length = std::min(plain.size() - begin, count - filled);
        std::copy_n(plain.begin() + static_cast<std::ptrdiff_t>(begin), length, target.begin() + static_cast<std::ptrdiff_t>(filled));
        filled += length;
    }

    return count;
}

bool HpakFileReader::isWaiting(std::uint64_t offset) noexcept {
    return isRangeWaiting(offset, kReadyBytes);
}

// A shard that does not open answers false, so the read that follows throws why.
bool HpakFileReader::isRangeWaiting(std::uint64_t offset, std::uint64_t length) noexcept {
    try {
        return offset < file.size && bringBack(offset, offset + std::min(length, file.size - offset));
    } catch (const std::exception&) {
        return false;
    }
}

bool HpakFileReader::bringBack(std::uint64_t offset, std::uint64_t end) const {
    if (!lost) {
        return false;
    }

    std::vector<Catalog::Chunk> gone;
    for (std::uint64_t part = catalog->findPart(file, offset); part < file.firstPart + file.partCount; ++part) {
        const Catalog::Part piece = catalog->getPart(part);
        if (piece.offset >= end) {
            break;
        }

        const Catalog::Chunk chunk = catalog->getChunk(piece.chunk);
        if (!shards->hasChunk(chunk)) {
            gone.push_back(chunk);
        }
    }

    return !gone.empty() && lost->ask(shards, gone);
}

} // namespace haylen::content
