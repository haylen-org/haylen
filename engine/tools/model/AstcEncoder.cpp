#include "model/AstcEncoder.hpp"

#include <astcenc.h>

#include <memory>
#include <stdexcept>

#include "model/EncoderThreads.hpp"

namespace haylen::tools::model {

void AstcEncoder::ContextRelease::operator()(astcenc_context* context) const noexcept {
    astcenc_context_free(context);
}

// The encoder searches from its fastest preset at a quality of 0 to its thorough preset at 1, and every thread of the machine encodes a share of the blocks of each level.
std::vector<std::vector<std::uint8_t>> AstcEncoder::encode(const TextureLevels& levels, const graphics::KtxWriter::Format& format, double quality) {
    const astcenc_profile profile = levels.isHdr() ? ASTCENC_PRF_HDR_RGB_LDR_A : levels.isSrgb() ? ASTCENC_PRF_LDR_SRGB : ASTCENC_PRF_LDR;
    const auto effort = static_cast<float>(ASTCENC_PRE_FASTEST + quality * (ASTCENC_PRE_THOROUGH - ASTCENC_PRE_FASTEST));
    astcenc_config config{};
    check(astcenc_config_init(profile, static_cast<unsigned>(format.blockWidth), static_cast<unsigned>(format.blockHeight), 1, effort, 0, &config));

    const unsigned threads = EncoderThreads::getCount();
    astcenc_context* made = nullptr;
    check(astcenc_context_alloc(&config, threads, &made, nullptr));
    const std::unique_ptr<astcenc_context, ContextRelease> context(made);

    static constexpr astcenc_swizzle kSwizzle{ASTCENC_SWZ_R, ASTCENC_SWZ_G, ASTCENC_SWZ_B, ASTCENC_SWZ_A};
    std::vector<std::vector<std::uint8_t>> encoded;
    const std::span<const TextureLevels::Level> all = levels.getLevels();
    for (std::size_t index = 0; index < all.size(); ++index) {
        const TextureLevels::Level& level = all[index];
        std::vector<std::uint8_t> bytes;
        std::vector<std::uint16_t> halves;
        void* pixels = nullptr;
        if (levels.isHdr()) {
            halves = levels.toHalves(index, 0.0F);
            pixels = halves.data();
        } else {
            bytes = levels.toBytes(index);
            pixels = bytes.data();
        }

        astcenc_image image{.dim_x = static_cast<unsigned>(level.width), .dim_y = static_cast<unsigned>(level.height), .dim_z = 1, .data_type = levels.isHdr() ? ASTCENC_TYPE_F16 : ASTCENC_TYPE_U8, .data = &pixels};
        std::vector<std::uint8_t>& blocks = encoded.emplace_back(graphics::KtxWriter::getLevelBytes(format, level.width, level.height));
        // clang-format off
        EncoderThreads::run(threads, [&](unsigned thread) {
            check(astcenc_compress_image(context.get(), &image, &kSwizzle, blocks.data(), blocks.size(), thread));
        });
        // clang-format on
        check(astcenc_compress_reset(context.get()));
    }

    return encoded;
}

void AstcEncoder::check(int result) {
    if (result != ASTCENC_SUCCESS) {
        throw std::runtime_error("The encoder of ASTC could not encode the image.");
    }
}

} // namespace haylen::tools::model
