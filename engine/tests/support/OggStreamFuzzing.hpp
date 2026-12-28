#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/io/MemoryReader.hpp"
#include "support/OggPages.hpp"

namespace haylen::test {

// Reads an input of a fuzzer as an Ogg file of the stream, whose pages take valid checksums first, so the changed bytes reach the reader of the packets and the decoder. It reads the start of the sound and moves through it. A read gives at most the frames asked for, and a file that does not decode throws `std::runtime_error`.
template <typename Stream> class OggStreamFuzzing final {
  public:
    static void run(const std::uint8_t* data, std::size_t size) {
        std::vector<std::uint8_t> file(data, data + size);
        for (const std::size_t page : OggPages::find(file)) {
            OggPages::sign(file, page);
        }

        try {
            Stream stream(std::make_shared<io::MemoryReader>(std::make_shared<const std::vector<std::uint8_t>>(std::move(file))));
            std::vector<float> block(kBlock * stream.getChannels());
            static_cast<void>(stream.getLength());

            for (const std::uint64_t frame : kFrames) {
                const bool found = stream.seek(frame);
                const std::uint64_t count = stream.read(block);
                if (count > kBlock || (!found && count > 0)) {
                    std::abort();
                }
            }
        } catch (const std::runtime_error&) {
            return;
        }
    }

  private:
    static constexpr std::size_t kBlock = 4096;
    static constexpr std::array<std::uint64_t, 5> kFrames{0, 4800, 200000, 1, 100000};
};

} // namespace haylen::test
