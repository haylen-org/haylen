#pragma once

#include <cstdint>
#include <vector>

#include "graphics/KtxWriter.hpp"
#include "model/TextureLevels.hpp"

struct astcenc_context;

namespace haylen::tools::model {

// Encodes the levels of a texture in ASTC with the encoder of ASTC, in the blocks of its LDR profiles for an image of 8 bits for each channel, of sRGB or of linear values, and of its HDR profile for an image of high dynamic range, whose alpha stays from 0 to 1.
class AstcEncoder final {
  public:
    // The blocks of each level in the format, at a quality from 0 for the fastest search to 1 for the most thorough one. Throws `std::runtime_error` when the encoder fails.
    [[nodiscard]] static std::vector<std::vector<std::uint8_t>> encode(const TextureLevels& levels, const graphics::KtxWriter::Format& format, double quality);

  private:
    // Frees a context of the encoder.
    struct ContextRelease {
        void operator()(astcenc_context* context) const noexcept;
    };

    // Throws for a result of the encoder that is no success.
    static void check(int result);
};

} // namespace haylen::tools::model
