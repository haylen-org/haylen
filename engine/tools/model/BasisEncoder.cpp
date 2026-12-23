#include "model/BasisEncoder.hpp"

#include <basisu_comp.h>

#include <cmath>
#include <cstring>
#include <mutex>
#include <stdexcept>

#include "model/EncoderThreads.hpp"

namespace haylen::tools::model {

std::vector<std::uint8_t> BasisEncoder::encode(const TextureLevels& levels, Mode mode, double quality) {
    static_assert(sizeof(basisu::color_rgba) == 4);
    if (mode == Mode::Etc1s && levels.isHdr()) {
        throw std::invalid_argument("ETC1S keeps no light of high dynamic range. Encode the image as \"uastc\", \"astc\", \"bc\" or \"none\".");
    }

    initialize();
    const basist::basis_tex_format format = mode == Mode::Etc1s ? basist::basis_tex_format::cETC1S : levels.isHdr() ? basist::basis_tex_format::cUASTC_HDR_4x4 : basist::basis_tex_format::cUASTC_LDR_4x4;
    const int level = 1 + static_cast<int>(std::lround(quality * 99.0));

    basisu::basis_compressor_params params;
    if (!params.set_format_mode_and_quality_effort(format, level)) {
        throw std::runtime_error("The encoder of Basis Universal refused its settings.");
    }

    params.set_srgb_options(levels.isSrgb());
    params.m_create_ktx2_file = true;
    params.m_ktx2_uastc_supercompression = basist::KTX2_SS_ZSTANDARD;
    params.m_read_source_images = false;
    params.m_write_output_basis_or_ktx2_files = false;
    params.m_status_output = false;
    params.m_mip_gen = false;

    // Every level comes from the levels themselves, so the levels of every format of the texture average the same light.
    const std::span<const TextureLevels::Level> all = levels.getLevels();
    basisu::vector<basisu::image> images;
    basisu::vector<basisu::imagef> lights;
    for (std::size_t index = 0; index < all.size(); ++index) {
        const auto width = static_cast<std::uint32_t>(all[index].width);
        const auto height = static_cast<std::uint32_t>(all[index].height);
        if (levels.isHdr()) {
            basisu::imagef& light = lights.enlarge(1)->resize(width, height);
            const std::vector<float>& values = all[index].values;
            for (std::size_t pixel = 0; pixel * 4U < values.size(); ++pixel) {
                basisu::vec4F& texel = light.get_ptr()[pixel];
                for (std::uint32_t channel = 0; channel < 4; ++channel) {
                    texel[channel] = values[pixel * 4U + channel];
                }
            }
        } else {
            const std::vector<std::uint8_t> bytes = levels.toBytes(index);
            basisu::image& image = images.enlarge(1)->resize(width, height);
            std::memcpy(image.get_ptr(), bytes.data(), bytes.size());
        }
    }

    if (levels.isHdr()) {
        params.m_source_images_hdr.push_back(lights[0]);
        lights.erase_index(0);
        if (!lights.empty()) {
            params.m_source_mipmap_images_hdr.push_back(lights);
        }
    } else {
        params.m_source_images.push_back(images[0]);
        images.erase_index(0);
        if (!images.empty()) {
            params.m_source_mipmap_images.push_back(images);
        }
    }

    basisu::job_pool pool(EncoderThreads::getCount());
    params.m_multithreading = true;
    params.m_pJob_pool = &pool;

    basisu::basis_compressor compressor;
    if (!compressor.init(params) || compressor.process() != basisu::basis_compressor::cECSuccess) {
        throw std::runtime_error("The encoder of Basis Universal could not encode the image.");
    }

    const basisu::uint8_vec& file = compressor.get_output_ktx2_file();
    return {file.begin(), file.end()};
}

void BasisEncoder::initialize() {
    static std::once_flag initialized;
    std::call_once(initialized, [] { basisu::basisu_encoder_init(); });
}

} // namespace haylen::tools::model
