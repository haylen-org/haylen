#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <stdexcept>
#include <vector>

#include "audio/OpusStream.hpp"
#include "haylen/io/MemoryReader.hpp"
#include "support/OggPages.hpp"

// The entry point libFuzzer calls with each input it generates, which is an Ogg Opus file whose pages take valid checksums first, so the changed bytes reach the reader of the packets and the decoder. It reads the start of the sound and moves through it. A read gives at most the frames asked for, and a file that does not decode throws `std::runtime_error`.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    static constexpr std::array<std::uint64_t, 5> kFrames{0, 4800, 200000, 1, 100000};
    std::vector<std::uint8_t> file(data, data + size);
    for (const std::size_t page : haylen::test::OggPages::find(file)) {
        haylen::test::OggPages::sign(file, page);
    }

    try {
        haylen::audio::OpusStream stream(std::make_shared<haylen::io::MemoryReader>(std::make_shared<const std::vector<std::uint8_t>>(std::move(file))));
        std::vector<float> block(std::size_t{4096} * stream.getChannels());
        static_cast<void>(stream.getLength());

        for (const std::uint64_t frame : kFrames) {
            const bool found = stream.seek(frame);
            const std::uint64_t count = stream.read(block);
            if (count > 4096 || (!found && count > 0)) {
                std::abort();
            }
        }
    } catch (const std::runtime_error&) {
        return 0;
    }

    return 0;
}
