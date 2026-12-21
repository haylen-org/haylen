#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>

#include "audio/HrtfFile.hpp"
#include "haylen/content/Error.hpp"

// The entry point libFuzzer calls with each input it generates, which reads as a `.hrtf` file and as the responses after a valid header, whose length the first byte picks, so the inputs reach every check of the reader and of the set, and every set it reads must place a sound in any direction.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const std::span<const std::uint8_t> input(data, size);
    std::vector<std::uint8_t> framed;
    if (!input.empty()) {
        const std::uint32_t length = 1U + input[0] % 16U;
        const std::size_t responseSize = (2 + 2 * static_cast<std::size_t>(length)) * sizeof(float);
        const auto count = static_cast<std::uint32_t>((input.size() - 1) / responseSize);
        for (const std::uint32_t field : {haylen::audio::HrtfFile::kMagic, haylen::audio::HrtfFile::kVersion, 48000U, length, count}) {
            for (std::size_t shift = 0; shift < 32; shift += 8) {
                framed.push_back(static_cast<std::uint8_t>(field >> shift));
            }
        }
        framed.insert(framed.end(), input.begin() + 1, input.begin() + 1 + static_cast<std::ptrdiff_t>(count * responseSize));
    }

    for (const std::span<const std::uint8_t> bytes : {input, std::span<const std::uint8_t>(framed)}) {
        try {
            const haylen::audio::HrtfSet set = haylen::audio::HrtfFile::decode(bytes, "fuzz.hrtf");
            std::vector<float> left(set.getLength());
            std::vector<float> right(set.getLength());
            static_cast<void>(set.interpolate(0.7F, -0.3F, left, right));
        } catch (const haylen::content::Error&) {}
    }
    return 0;
}
