#include "audio/OggPageIndex.hpp"

#include <algorithm>
#include <iterator>

#include "haylen/io/PackageReader.hpp"

namespace haylen::audio {

bool OggPageIndex::startsWith(io::PackageReader& reader, std::span<const std::uint8_t> bytes) {
    std::array<std::uint8_t, OggPage::kLargestHeader> start{};
    const std::span<const std::uint8_t> head = std::span(start).first(reader.read(0, start));
    const std::optional<OggPage> page = OggPage::holdsHeader(head) ? OggPage::parse(head) : std::nullopt;
    if (!page) {
        return false;
    }

    std::vector<std::uint8_t> first(bytes.size());
    return reader.read(page->getHeaderSize(), first) == first.size() && std::ranges::equal(first, bytes);
}

OggPageIndex::OggPageIndex(io::PackageReader& value, std::uint64_t largest) : reader(value), largestFrames(largest) {}

void OggPageIndex::restart(std::uint64_t offset) noexcept {
    recording = offset;
}

void OggPageIndex::record(std::uint64_t offset, std::span<const std::uint8_t> bytes) {
    while (recording) {
        if (*recording < offset) {
            recording.reset();
            return;
        }

        if (*recording - offset >= bytes.size()) {
            return;
        }

        const std::span<const std::uint8_t> rest = bytes.subspan(static_cast<std::size_t>(*recording - offset));
        if (!OggPage::holdsHeader(rest)) {
            return;
        }

        const std::optional<OggPage> parsed = OggPage::parse(rest);
        if (!parsed) {
            recording.reset();
            return;
        }

        if (isResumable(*parsed)) {
            add({*recording, parsed->getGranule()});
        }

        *recording += parsed->getSize();
    }
}

std::optional<OggPageIndex::Page> OggPageIndex::find(std::uint64_t frame) {
    const auto after = std::ranges::upper_bound(pages, frame, std::ranges::less{}, &Page::frames);
    std::optional<Page> best;
    if (after != pages.begin()) {
        best = *std::prev(after);
    }

    std::uint64_t low = best ? best->offset : 0;
    std::uint64_t high = after != pages.end() ? after->offset : reader.getSize();

    // The best page lies between the known pages around the frame, and halving a wide span finds it in a few reads.
    while (high - low > kHopSpan) {
        const std::uint64_t middle = low + (high - low) / 2;
        const std::optional<Page> found = synchronize(middle, high);
        if (found && found->frames <= frame) {
            best = found;
            low = found->offset;
            continue;
        }

        high = middle;
    }

    // A short span is read header by header, since every page in it starts where the one before it ends.
    for (std::uint64_t offset = low; offset < high;) {
        const std::optional<OggPage> parsed = readHeader(offset);
        if (!parsed) {
            break;
        }

        if (isResumable(*parsed)) {
            if (parsed->getGranule() > frame) {
                break;
            }

            best = Page{offset, parsed->getGranule()};
            add(*best);
        }

        offset += parsed->getSize();
    }

    return best;
}

std::optional<OggPage> OggPageIndex::readLast() {
    const std::uint64_t size = reader.getSize();
    pageBytes.resize(static_cast<std::size_t>(std::min<std::uint64_t>(size, OggPage::kLargestPage)));
    reader.readExactly(size - pageBytes.size(), pageBytes);

    // The granule position of the last page that a packet ends on counts the frames up to the end of the file.
    for (std::size_t start = pageBytes.size(); start-- > 0;) {
        const std::span<const std::uint8_t> rest = std::span(pageBytes).subspan(start);
        if (!OggPage::holdsHeader(rest)) {
            continue;
        }

        const std::optional<OggPage> parsed = OggPage::parse(rest);
        if (parsed && parsed->getGranule() != OggPage::kNoGranule && parsed->isIntact(rest)) {
            return parsed;
        }
    }

    return std::nullopt;
}

// A granule position of zero belongs to the header packets, after which decoding starts only from the start of the file.
bool OggPageIndex::isResumable(const OggPage& page) const noexcept {
    return page.endsPacket() && page.getGranule() > 0 && page.getGranule() <= largestFrames;
}

std::optional<OggPage> OggPageIndex::readHeader(std::uint64_t offset) {
    const std::span<std::uint8_t> bytes = std::span(headerBytes).first(reader.read(offset, headerBytes));
    return OggPage::holdsHeader(bytes) ? OggPage::parse(bytes) : std::nullopt;
}

// Reads a whole page and checks its checksum, which tells a page from bytes inside a packet that only look like one.
std::optional<OggPage> OggPageIndex::readCheckedPage(std::uint64_t offset) {
    const std::optional<OggPage> parsed = readHeader(offset);
    if (!parsed || offset + parsed->getSize() > reader.getSize()) {
        return std::nullopt;
    }

    pageBytes.resize(static_cast<std::size_t>(parsed->getSize()));
    reader.readExactly(offset, pageBytes);
    return parsed->isIntact(pageBytes) ? parsed : std::nullopt;
}

// Finds the first page after which decoding can start between two offsets of the file, and records it.
std::optional<OggPageIndex::Page> OggPageIndex::synchronize(std::uint64_t from, std::uint64_t to) {
    probeBytes.resize(kProbeSize);
    for (std::uint64_t offset = from; offset < to;) {
        const std::size_t count = reader.read(offset, std::span(probeBytes).first(static_cast<std::size_t>(std::min<std::uint64_t>(kProbeSize, to - offset + OggPage::kCapture.size() - 1))));
        if (count < OggPage::kCapture.size()) {
            return std::nullopt;
        }

        for (std::size_t start = 0; start + OggPage::kCapture.size() <= count && offset + start < to; ++start) {
            if (!std::equal(OggPage::kCapture.begin(), OggPage::kCapture.end(), probeBytes.begin() + static_cast<std::ptrdiff_t>(start))) {
                continue;
            }

            std::optional<OggPage> parsed = readCheckedPage(offset + start);
            if (!parsed) {
                continue;
            }

            // Once one page is found, the next pages start where each one ends.
            std::uint64_t at = offset + start;
            while (parsed && !isResumable(*parsed)) {
                at += parsed->getSize();
                parsed = at < to ? readHeader(at) : std::nullopt;
            }

            if (!parsed) {
                return std::nullopt;
            }

            const Page found{at, parsed->getGranule()};
            add(found);
            return found;
        }

        offset += count - (OggPage::kCapture.size() - 1);
    }

    return std::nullopt;
}

void OggPageIndex::add(const Page& page) {
    const auto at = std::ranges::lower_bound(pages, page.offset, std::ranges::less{}, &Page::offset);
    if (at != pages.end() && at->offset == page.offset) {
        return;
    }

    pages.insert(at, page);
}

} // namespace haylen::audio
