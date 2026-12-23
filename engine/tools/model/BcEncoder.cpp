#include "model/BcEncoder.hpp"

#include <basisu_bc7e_scalar.h>
#include <basisu_transcoder.h>

#include <basisu_astc_hdr_core.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>

#include "model/EncoderThreads.hpp"

namespace haylen::tools::model {

std::vector<std::vector<std::uint8_t>> BcEncoder::encode(const TextureLevels& levels, double quality) {
    initialize();
    std::vector<std::vector<std::uint8_t>> encoded;
    const std::span<const TextureLevels::Level> all = levels.getLevels();
    for (std::size_t index = 0; index < all.size(); ++index) {
        const TextureLevels::Level& level = all[index];
        if (levels.isHdr()) {
            encoded.push_back(encodeBc6h(levels.toHalves(index, 0.0F), level.width, level.height, quality));
        } else {
            encoded.push_back(encodeBc7(levels.toBytes(index), level.width, level.height, levels.isSrgb(), quality));
        }
    }

    return encoded;
}

// The searches of the encoder of BC7 run from its fastest to its slowest across the qualities, and each block repeats the last row and column of a level that its pixels pass.
std::vector<std::uint8_t> BcEncoder::encodeBc7(std::span<const std::uint8_t> pixels, int width, int height, bool perceptual, double quality) {
    using Init = void (*)(bc7e_scalar::bc7e_compress_block_params*, bool);
    static constexpr std::array<Init, 7> kSearches{bc7e_scalar::bc7e_compress_block_params_init_ultrafast, bc7e_scalar::bc7e_compress_block_params_init_veryfast, bc7e_scalar::bc7e_compress_block_params_init_fast, bc7e_scalar::bc7e_compress_block_params_init_basic, bc7e_scalar::bc7e_compress_block_params_init_slow, bc7e_scalar::bc7e_compress_block_params_init_veryslow, bc7e_scalar::bc7e_compress_block_params_init_slowest};

    const auto search = std::min(kSearches.size() - 1, static_cast<std::size_t>(quality * static_cast<double>(kSearches.size())));
    bc7e_scalar::bc7e_compress_block_params params{};
    kSearches[search](&params, perceptual);

    const int columns = (width + 3) / 4;
    const int rows = (height + 3) / 4;
    std::vector<std::uint8_t> blocks(static_cast<std::size_t>(columns) * static_cast<std::size_t>(rows) * kBlockBytes);
    // clang-format off
    encodeRows(rows, [&](int row) {
        std::vector<std::uint32_t> source(static_cast<std::size_t>(columns) * kBlockPixels);
        for (int column = 0; column < columns; ++column) {
            for (std::size_t texel = 0; texel < kBlockPixels; ++texel) {
                const int x = std::min(column * 4 + static_cast<int>(texel % 4), width - 1);
                const int y = std::min(row * 4 + static_cast<int>(texel / 4), height - 1);
                const std::size_t offset = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)) * 4U;
                std::memcpy(&source[static_cast<std::size_t>(column) * kBlockPixels + texel], &pixels[offset], 4);
            }
        }

        std::vector<std::uint64_t> output(static_cast<std::size_t>(columns) * 2U);
        bc7e_scalar::bc7e_compress_blocks(static_cast<std::uint32_t>(columns), output.data(), source.data(), &params);
        std::memcpy(&blocks[static_cast<std::size_t>(row) * static_cast<std::size_t>(columns) * kBlockBytes], output.data(), output.size() * sizeof(std::uint64_t));
    });
    // clang-format on
    return blocks;
}

// The encoder of BC6H tries more modes of endpoints and more patterns of two subsets as the quality grows, and assigns its weights by every choice at the highest qualities.
std::vector<std::uint8_t> BcEncoder::encodeBc6h(std::span<const std::uint16_t> halves, int width, int height, double quality) {
    basist::astc_6x6_hdr::fast_bc6h_params params;
    params.m_num_diff_endpoint_modes_to_try = quality < 1.0 / 3.0 ? basist::astc_6x6_hdr::BC6H_NUM_DIFF_ENDPOINT_MODES_TO_TRY_2 : quality < 2.0 / 3.0 ? basist::astc_6x6_hdr::BC6H_NUM_DIFF_ENDPOINT_MODES_TO_TRY_4 : basist::astc_6x6_hdr::BC6H_NUM_DIFF_ENDPOINT_MODES_TO_TRY_9;
    params.m_max_2subset_pats_to_try = 1U + static_cast<std::uint32_t>(std::lround(quality * 31.0));
    params.m_hq_ls = true;
    params.m_brute_force_weight4_assignment = quality >= 0.9;

    const int columns = (width + 3) / 4;
    const int rows = (height + 3) / 4;
    std::vector<std::uint8_t> blocks(static_cast<std::size_t>(columns) * static_cast<std::size_t>(rows) * kBlockBytes);
    // clang-format off
    encodeRows(rows, [&](int row) {
        std::array<basist::half_float, kBlockPixels * 3U> source{};
        for (int column = 0; column < columns; ++column) {
            for (std::size_t texel = 0; texel < kBlockPixels; ++texel) {
                const int x = std::min(column * 4 + static_cast<int>(texel % 4), width - 1);
                const int y = std::min(row * 4 + static_cast<int>(texel / 4), height - 1);
                const std::size_t offset = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)) * 4U;
                std::copy_n(&halves[offset], 3, &source[texel * 3U]);
            }

            basist::bc6h_block block{};
            basist::astc_6x6_hdr::fast_encode_bc6h(source.data(), &block, params);
            std::memcpy(&blocks[(static_cast<std::size_t>(row) * static_cast<std::size_t>(columns) + static_cast<std::size_t>(column)) * kBlockBytes], &block, kBlockBytes);
        }
    });
    // clang-format on
    return blocks;
}

// Each thread takes the next row that no thread took yet, so the rows of blocks spread evenly over the threads.
void BcEncoder::encodeRows(int rows, const std::function<void(int row)>& encodeRow) {
    std::atomic<int> next = 0;
    // clang-format off
    EncoderThreads::run(EncoderThreads::getCount(), [&](unsigned) {
        for (int row = next++; row < rows; row = next++) {
            encodeRow(row);
        }
    });
    // clang-format on
}

// The encoder of BC7 builds its tables once, and the encoder of BC6H reads the tables of the transcoder.
void BcEncoder::initialize() {
    static std::once_flag initialized;
    // clang-format off
    std::call_once(initialized, [] {
        bc7e_scalar::bc7e_compress_block_init();
        basist::basisu_transcoder_init();
    });
    // clang-format on
}

} // namespace haylen::tools::model
