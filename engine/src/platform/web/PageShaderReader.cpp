#include "platform/web/PageShaderReader.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>

#include "platform/web/PageShaderFiles.hpp"

namespace haylen::platform::web {

std::size_t PageShaderReader::read(std::uint64_t offset, std::span<std::uint8_t> target) {
    if (offset >= entry.size) {
        return 0;
    }

    const std::span<std::uint8_t> bytes = target.first(static_cast<std::size_t>(std::min<std::uint64_t>(target.size(), entry.size - offset)));
    if (offset >= entry.headSize || offset + bytes.size() > entry.headSize) {
        requireCode(offset);
    }

    std::size_t filled = 0;
    while (filled < bytes.size()) {
        filled += readPart(offset + filled, bytes.subspan(filled));
    }

    return filled;
}

void PageShaderReader::requireCode(std::uint64_t offset) const {
    switch (PageShaderFiles::request(entry.file, entry.version)) {
    case PageShaderFiles::State::Waiting:
        throw Waiting("The code of the shaders of 3D is still on its way.", offset);
    case PageShaderFiles::State::Failed:
        throw std::runtime_error(PageShaderFiles::describeFailure(entry.file));
    case PageShaderFiles::State::Arrived:
        break;
    }
}

// The ranges follow each other in the file with the code, so the place of a byte is the sizes of the ranges before its own and its distance from the start of that one.
std::size_t PageShaderReader::readPart(std::uint64_t offset, std::span<std::uint8_t> target) const {
    if (offset < entry.headSize) {
        const std::span<std::uint8_t> head = target.first(static_cast<std::size_t>(std::min<std::uint64_t>(target.size(), entry.headSize - offset)));
        PageShaderFiles::read(indexFile, entry.headOffset + offset, head);
        return head.size();
    }

    std::uint64_t place = entry.offset;
    for (const PageShaderPackage::Range& range : entry.ranges) {
        if (offset < range.start || offset - range.start >= range.size) {
            place += range.size;
            continue;
        }

        const std::uint64_t inside = offset - range.start;
        const std::span<std::uint8_t> held = target.first(static_cast<std::size_t>(std::min<std::uint64_t>(target.size(), range.size - inside)));
        const std::uint64_t size = PageShaderFiles::getSize(entry.file);
        if (place > size || inside > size - place || held.size() > size - place - inside) {
            break;
        }

        PageShaderFiles::read(entry.file, place + inside, held);
        return held.size();
    }

    throw std::runtime_error(std::format("The file \"{}\" next to the runtime script is damaged or was not made by this version of Haylen. Upload every file of the web SDK again.", entry.file));
}

bool PageShaderReader::isWaiting(std::uint64_t offset) noexcept {
    return isRangeWaiting(offset, kReadyBytes);
}

// One file holds the code of a package, so any byte past the head waits for all of it.
bool PageShaderReader::isRangeWaiting(std::uint64_t offset, std::uint64_t length) noexcept {
    return std::min(entry.size, offset + length) > entry.headSize && PageShaderFiles::request(entry.file, entry.version) == PageShaderFiles::State::Waiting;
}

} // namespace haylen::platform::web
