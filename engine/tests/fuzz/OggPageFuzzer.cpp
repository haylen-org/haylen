#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <optional>
#include <vector>

#include "audio/OggPageIndex.hpp"
#include "haylen/io/MemoryReader.hpp"

// The entry point libFuzzer calls with each input it generates, which is an Ogg file for the index of its pages. The index tells whether its first packet starts like Vorbis, reads its last page, records its pages as decoding in order does and searches it for frames up to past the largest granule position, from what it recorded and in a new index that bisects the file. Every page it finds must start inside the file and end at or before the frame and the largest one that a decoder counts.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    static constexpr std::array<std::uint8_t, 7> kVorbis{1, 'v', 'o', 'r', 'b', 'i', 's'};
    static constexpr std::uint64_t kLargestFrames = 0x7FFFFFFF;
    static constexpr std::array<std::uint64_t, 6> kFrames{0, 1, 4096, 1'000'000, kLargestFrames, std::uint64_t{1} << 40U};
    auto bytes = std::make_shared<const std::vector<std::uint8_t>>(data, data + size);
    haylen::io::MemoryReader reader(bytes);
    static_cast<void>(haylen::audio::OggPageIndex::startsWith(reader, kVorbis));

    haylen::audio::OggPageIndex recorded(reader, kLargestFrames);
    static_cast<void>(recorded.readLast());
    recorded.restart(0);
    recorded.record(0, *bytes);

    for (const std::uint64_t frame : kFrames) {
        haylen::audio::OggPageIndex fresh(reader, kLargestFrames);

        for (haylen::audio::OggPageIndex* index : {&recorded, &fresh}) {
            const std::optional<haylen::audio::OggPageIndex::Page> found = index->find(frame);
            if (found && (found->offset >= size || found->frames > frame || found->frames > kLargestFrames)) {
                std::abort();
            }
        }
    }

    return 0;
}
