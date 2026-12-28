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

// Opens the inputs of the fuzzers of sound files as a stream, reads the start of the sound and moves through it. A read gives at most the frames asked for, and a file that does not decode throws `std::runtime_error`.
class SoundStreamFuzzing final {
  public:
    template <typename Stream> static void play(std::vector<std::uint8_t> file) {
        run<Stream>(std::move(file), AfterMiss::ReadsOn);
    }

    // Gives the pages of an Ogg file valid checksums first, so the changed bytes reach the reader of the packets and the decoder. The streams of Ogg files give no frames after a seek to a frame that the file lacks.
    template <typename Stream> static void playOgg(std::vector<std::uint8_t> file) {
        for (const std::size_t page : OggPages::find(file)) {
            OggPages::sign(file, page);
        }

        run<Stream>(std::move(file), AfterMiss::Ends);
    }

  private:
    // What a stream does after a seek to a frame that its file lacks.
    enum class AfterMiss : std::uint8_t {
        ReadsOn,
        Ends,
    };

    static constexpr std::size_t kBlock = 4096;
    static constexpr std::array<std::uint64_t, 5> kFrames{0, 4800, 200000, 1, 100000};

    template <typename Stream> static void run(std::vector<std::uint8_t> file, AfterMiss afterMiss) {
        try {
            Stream stream(std::make_shared<io::MemoryReader>(std::make_shared<const std::vector<std::uint8_t>>(std::move(file))));
            std::vector<float> block(kBlock * stream.getChannels());
            static_cast<void>(stream.getLength());

            for (const std::uint64_t frame : kFrames) {
                const bool found = stream.seek(frame);
                const std::uint64_t count = stream.read(block);
                const bool allowed = found || afterMiss == AfterMiss::ReadsOn || count == 0;
                if (count > kBlock || !allowed) {
                    std::abort();
                }
            }
        } catch (const std::runtime_error&) {
            return;
        }
    }
};

} // namespace haylen::test
