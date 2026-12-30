#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics {

// The samplers of the GPU device, one for each set of texture options that every texture with those options shares, and the checks of those options against the device. A device holds few samplers, so one goes once no texture holds it and no draw asked for it for a while.
class SamplerCache final {
  public:
    // How many frames a sampler that no texture holds stays after a draw asked for it.
    static constexpr std::uint64_t kIdleFrames = 60;

    explicit SamplerCache(gpu::Device& device) noexcept : gpu(&device) {}
    ~SamplerCache();

    SamplerCache(const SamplerCache&) = delete;
    SamplerCache& operator=(const SamplerCache&) = delete;

    // Returns the sampler of the options for a texture, making it on first use, which stays while the texture holds it. Options without mipmaps read only the image itself.
    [[nodiscard]] std::shared_ptr<const gpu::Device::Sampler> share(const Texture::Options& options);

    // Returns the sampler of the options for the draws of a frame.
    [[nodiscard]] gpu::Device::Sampler get(const Texture::Options& options);

    // Lets go of the samplers that nothing uses, once a frame after the device took its draws.
    void collect();

    // Checks the sampling of the options against the device, with their mipmaps settled. Throws `std::invalid_argument` with a sentence for options that the device cannot sample with.
    void check(const Texture::Options& options) const;

    // Reaches the device that stands in for a lost one, on which no sampler is until `restore`.
    void leave(gpu::Device& standIn) noexcept {
        gpu = &standIn;
    }

    // Makes every sampler again on the device that replaces a lost one, under the handle it had.
    void restore(gpu::Device& replacement);

  private:
    struct Entry {
        Texture::Options options{};
        std::shared_ptr<const gpu::Device::Sampler> sampler;

        // The last frame whose draws asked for the sampler besides the textures that hold it.
        std::optional<std::uint64_t> asked;
    };

    [[nodiscard]] Entry& find(Texture::Options options);
    [[nodiscard]] static gpu::Device::SamplerDesc describe(const Texture::Options& options) noexcept;
    [[nodiscard]] static gpu::Device::Filter toFilter(Texture::Filter filter) noexcept;

    gpu::Device* gpu;
    std::vector<Entry> samplers;
    std::uint64_t frame = 0;
};

} // namespace haylen::graphics
