#include "audio/OggPacketReader.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace haylen::audio {

OggPacketReader::OggPacketReader(std::shared_ptr<io::PackageReader> value, std::uint64_t largestFrames) : file(std::move(value)), index(*file, largestFrames), window(kWindowSize) {
    index.restart(0);
}

void OggPacketReader::restart(std::uint64_t offset) noexcept {
    page.reset();
    pageOffset = offset;
    if (offset >= windowOffset && offset - windowOffset <= windowSize) {
        return;
    }

    windowOffset = offset;
    windowSize = 0;
    index.restart(offset);
}

bool OggPacketReader::restartAfter(std::uint64_t offset) {
    restart(offset);
    if (!readPage()) {
        return false;
    }

    segmentsTaken = page->getSegmentCount();
    return true;
}

bool OggPacketReader::read() {
    return advance(true);
}

bool OggPacketReader::skip() {
    return advance(false);
}

bool OggPacketReader::isPageDone() const noexcept {
    const std::span<const std::uint8_t> rest = getSegments().subspan(segmentsTaken);
    return std::ranges::all_of(rest, [](std::uint8_t size) { return size == 255; });
}

// A packet takes segments until one shorter than 255 bytes ends it, over as many pages as it needs. A page that goes on with a packet whose start was not read gives only the packets after it, and a page that starts anew drops the packet that waits for its rest.
bool OggPacketReader::advance(bool keep) {
    packet.clear();
    bool open = false;
    bool partial = false;

    while (true) {
        if (!page || segmentsTaken == page->getSegmentCount()) {
            if (!readPage()) {
                return false;
            }

            if (!page->isContinued()) {
                packet.clear();
                partial = false;
            } else if (!open) {
                partial = true;
            }

            continue;
        }

        const std::span<const std::uint8_t> bytes = takeSegments(open);
        if (keep && !partial) {
            if (packet.size() + bytes.size() > kLargestPacket) {
                throw std::runtime_error("The Ogg file holds a packet larger than 1 MiB, the most that a sound reads at once.");
            }

            packet.insert(packet.end(), bytes.begin(), bytes.end());
        }

        if (open) {
            continue;
        }

        if (!partial) {
            return true;
        }

        partial = false;
    }
}

// Takes the bytes of the next packet that the page holds, and tells whether the packet stays open for the next page.
std::span<const std::uint8_t> OggPacketReader::takeSegments(bool& open) noexcept {
    const std::span<const std::uint8_t> segments = getSegments();
    const std::size_t start = page->getHeaderSize() + bytesTaken;
    std::size_t size = 0;
    open = true;
    while (open && segmentsTaken < segments.size()) {
        const std::uint8_t segment = segments[segmentsTaken];
        size += segment;
        ++segmentsTaken;
        open = segment == 255;
    }

    bytesTaken += size;
    return getWindow(pageOffset).subspan(start, size);
}

bool OggPacketReader::readPage() {
    if (page && page->isLast()) {
        return false;
    }

    const std::uint64_t offset = page ? getNextPage() : pageOffset;
    std::span<const std::uint8_t> bytes = load(offset, OggPage::kLargestHeader);
    if (!OggPage::holdsHeader(bytes)) {
        return false;
    }

    const std::optional<OggPage> parsed = OggPage::parse(bytes);
    if (parsed) {
        bytes = load(offset, parsed->getSize());
        if (bytes.size() < parsed->getSize()) {
            return false;
        }
    }

    if (!parsed || !parsed->isIntact(bytes)) {
        throw std::runtime_error("The Ogg file is damaged. Export the sound again, or copy the file again from where it came.");
    }

    if (stream.value_or(parsed->getStream()) != parsed->getStream()) {
        return false;
    }

    stream = parsed->getStream();
    page = parsed;
    pageOffset = offset;
    segmentsTaken = 0;
    bytesTaken = 0;
    return true;
}

// Returns the bytes of the window from the offset, which hold the size unless the file ends first. The window moves to the offset only when it lacks some of them, so one read of the file brings many pages.
std::span<const std::uint8_t> OggPacketReader::load(std::uint64_t offset, std::size_t size) {
    const std::span<const std::uint8_t> held = getWindow(offset);
    if (held.size() >= size) {
        return held;
    }

    if (offset != windowOffset) {
        std::copy(held.begin(), held.end(), window.begin());
        windowOffset = offset;
        windowSize = held.size();
    }

    windowSize += file->read(windowOffset + windowSize, std::span(window).subspan(windowSize));
    index.record(windowOffset, std::span(window).first(windowSize));
    return getWindow(offset);
}

std::span<const std::uint8_t> OggPacketReader::getWindow(std::uint64_t offset) const noexcept {
    const std::span<const std::uint8_t> held = std::span(window).first(windowSize);
    return offset - windowOffset < windowSize ? held.subspan(static_cast<std::size_t>(offset - windowOffset)) : held.last(0);
}

} // namespace haylen::audio
