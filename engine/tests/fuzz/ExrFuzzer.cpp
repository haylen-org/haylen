#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include "model/TextureEncoder.hpp"

// The entry point libFuzzer calls with each input it generates, which follows the signature of an OpenEXR file so the reader reads past it. The model tool must either encode the light of an image of at most 1024 pixels on a side into the half floats of its mip levels and the KTX2 file of them, or fail with the error of data that is not such an image.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    std::vector<std::uint8_t> encoded{0x76, 0x2F, 0x31, 0x01};
    encoded.insert(encoded.end(), data, data + size);
    try {
        static_cast<void>(haylen::tools::model::TextureEncoder::encode(encoded, haylen::tools::model::TextureEncoder::kPlain, {.mipmaps = true}, 1024, {}));
    } catch (const std::runtime_error&) {}
    return 0;
}
