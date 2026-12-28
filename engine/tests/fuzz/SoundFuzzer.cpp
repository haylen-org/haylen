#include <cstddef>
#include <cstdint>

#include "audio/MiniaudioStream.hpp"
#include "support/SoundStreamFuzzing.hpp"

// The entry point libFuzzer calls with each input it generates, which is a WAV, FLAC or MP3 file.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    haylen::test::SoundStreamFuzzing::play<haylen::audio::MiniaudioStream>({data, data + size});
    return 0;
}
