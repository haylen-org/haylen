#include <cstddef>
#include <cstdint>

#include "audio/VorbisStream.hpp"
#include "support/SoundStreamFuzzing.hpp"

// The entry point libFuzzer calls with each input it generates, which is an Ogg Vorbis file.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    haylen::test::SoundStreamFuzzing::playOgg<haylen::audio::VorbisStream>({data, data + size});
    return 0;
}
