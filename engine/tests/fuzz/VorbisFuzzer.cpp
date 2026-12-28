#include <cstddef>
#include <cstdint>

#include "audio/VorbisStream.hpp"
#include "support/OggStreamFuzzing.hpp"

// The entry point libFuzzer calls with each input it generates, which is an Ogg Vorbis file.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    haylen::test::OggStreamFuzzing<haylen::audio::VorbisStream>::run(data, size);
    return 0;
}
