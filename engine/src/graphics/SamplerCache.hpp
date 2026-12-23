#pragma once

#include <utility>
#include <vector>

#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics {

// The samplers of the GPU device, one for each set of texture options that every texture with those options shares, and the checks of those options against the device.
class SamplerCache final {
  public:
    explicit SamplerCache(gpu::Device& device) noexcept : gpu(&device) {}
    ~SamplerCache();

    SamplerCache(const SamplerCache&) = delete;
    SamplerCache& operator=(const SamplerCache&) = delete;

    // Returns the sampler of the options, making it on first use. Options without mipmaps read only the image itself.
    [[nodiscard]] gpu::Device::Sampler get(Texture::Options options);

    // Checks the sampling of the options against the device, with their mipmaps settled, and gives a texture whose filters are all linear and that has mipmaps the most anisotropy of the device unless the options name one. Throws `std::invalid_argument` with a sentence for options that the device cannot sample with.
    [[nodiscard]] Texture::Options settle(Texture::Options options) const;

    // Reaches the device that stands in for a lost one, on which no sampler is until `restore`.
    void leave(gpu::Device& standIn) noexcept {
        gpu = &standIn;
    }

    // Makes every sampler again on the device that replaces a lost one, under the handle it had.
    void restore(gpu::Device& replacement);

  private:
    [[nodiscard]] static gpu::Device::SamplerDesc describe(const Texture::Options& options) noexcept;
    [[nodiscard]] static gpu::Device::Filter toFilter(Texture::Filter filter) noexcept;
    [[nodiscard]] static gpu::Device::BorderColor toBorderColor(Texture::BorderColor color) noexcept;
    [[nodiscard]] static gpu::Device::Wrap toWrap(Texture::Wrap wrap) noexcept;

    gpu::Device* gpu;
    std::vector<std::pair<Texture::Options, gpu::Device::Sampler>> samplers;
};

} // namespace haylen::graphics
