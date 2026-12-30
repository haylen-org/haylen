#include "haylen/io/PackageReader.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>

#include "haylen/io/Package.hpp"

namespace haylen::io {

bool PackageReader::isWaiting(std::uint64_t) noexcept {
    return false;
}

bool PackageReader::isRangeWaiting(std::uint64_t offset, std::uint64_t length) noexcept {
    const std::uint64_t end = std::min(getSize(), offset + length);
    bool waiting = false;
    for (std::uint64_t at = offset; at < end; at += kReadyBytes) {
        waiting = isWaiting(at) || waiting;
    }

    return waiting;
}

void PackageReader::readExactly(std::uint64_t offset, std::span<std::uint8_t> target) {
    std::size_t filled = 0;
    while (filled < target.size()) {
        const std::size_t count = read(offset + filled, target.subspan(filled));
        if (count == 0) {
            throw std::runtime_error("A file of the package ended before the bytes the app reads, so the package is damaged or changed while the app read it.");
        }

        filled += count;
    }
}

void PackageReader::readOrWait(std::uint64_t offset, std::span<std::uint8_t> target) {
    try {
        readExactly(offset, target);
    } catch (const Waiting&) {
        throw;
    } catch (const std::exception& failure) {
        const std::uint64_t end = offset + target.size();
        for (std::uint64_t at = offset; at < end; at += kReadyBytes) {
            if (isWaiting(at)) {
                throw Waiting(failure.what(), at);
            }
        }

        throw;
    }
}

std::vector<std::uint8_t> PackageReader::readRange(std::uint64_t offset, std::uint64_t length) {
    const std::uint64_t size = getSize();
    if (offset > size || length > size - offset) {
        throw std::runtime_error("A file of the package holds fewer bytes than the app reads, so the package is damaged or changed while the app read it.");
    }

    if (length > Package::kMaxReadSize) {
        throw std::runtime_error("A file of the package holds " + std::to_string(length) + " bytes where the app reads them at once, more than a whole read allows.");
    }

    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(length));
    readExactly(offset, bytes);
    return bytes;
}

} // namespace haylen::io
