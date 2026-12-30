#include "graphics/SamplerCache.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>
#include <string_view>

#include "haylen/graphics/TextureAssetOptions.hpp"
#include "haylen/graphics/UnsupportedError.hpp"

namespace haylen::graphics {

SamplerCache::~SamplerCache() {
    for (const Entry& entry : samplers) {
        gpu->destroy(*entry.sampler);
    }
}

// A sampler asked for without mipmaps, such as the one of a render target, reads only the image itself, since the textures that keep mipmaps settle them when they are made. The options reach here checked against the device, which gives a texture whose options name no anisotropy its own choice. The color space tells what the values mean and the copy of the content and the notice what a lost device leaves behind, not how the values are read, so textures that differ in them alone share their samplers.
SamplerCache::Entry& SamplerCache::find(Texture::Options options) {
    options.mipmaps = options.mipmaps.value_or(false);
    options.minFilter = options.getMinFilter();
    options.mipFilter = *options.mipmaps ? options.getMipFilter() : Texture::Filter::Nearest;
    options.anisotropy = options.getAnisotropy(gpu->getCapabilities().maxAnisotropy);
    options.colorSpace.reset();
    options.keepContent = true;
    options.announcesLoss = true;
    const auto found = std::ranges::find(samplers, options, &Entry::options);
    if (found != samplers.end()) {
        return *found;
    }

    // The list takes the entry before the device makes the sampler, so a failure of either leaves nothing behind.
    const auto sampler = std::make_shared<gpu::Device::Sampler>();
    samplers.push_back({.options = options, .sampler = sampler, .asked = {}});
    try {
        *sampler = gpu->makeSampler(describe(options));
    } catch (...) {
        samplers.pop_back();
        throw;
    }

    return samplers.back();
}

std::shared_ptr<const gpu::Device::Sampler> SamplerCache::share(const Texture::Options& options) {
    return find(options).sampler;
}

gpu::Device::Sampler SamplerCache::get(const Texture::Options& options) {
    Entry& entry = find(options);
    entry.asked = frame;
    return *entry.sampler;
}

void SamplerCache::collect() {
    ++frame;
    // clang-format off
    std::erase_if(samplers, [this](const Entry& entry) {
        if (entry.sampler.use_count() > 1 || (entry.asked && frame - *entry.asked <= kIdleFrames)) {
            return false;
        }

        gpu->destroy(*entry.sampler);
        return true;
    });
    // clang-format on
}

gpu::Device::SamplerDesc SamplerCache::describe(const Texture::Options& options) noexcept {
    return {
        .minification = toFilter(*options.minFilter),
        .magnification = toFilter(options.getFilter()),
        .mipmap = toFilter(*options.mipFilter),
        .wrapU = options.wrapU,
        .wrapV = options.wrapV,
        .wrapW = options.wrapW,
        .minLod = options.minLod,
        .maxLod = options.maxLod,
        .lodBias = options.lodBias,
        .maxAnisotropy = options.anisotropy.value_or(1),
        .borderColor = options.borderColor,
    };
}

void SamplerCache::restore(gpu::Device& replacement) {
    gpu = &replacement;
    for (const Entry& entry : samplers) {
        gpu::Device::SamplerDesc desc = describe(entry.options);
        desc.kept = *entry.sampler;
        static_cast<void>(gpu->makeSampler(desc));
    }
}

void SamplerCache::check(const Texture::Options& options) const {
    const gpu::Device::Capabilities& capabilities = gpu->getCapabilities();
    const std::string_view api = core::EnumNames<gpu::Api>::name(gpu->getApi());
    const int anisotropy = options.getAnisotropy(capabilities.maxAnisotropy);
    TextureAssetOptions::checkAnisotropy(anisotropy, capabilities.maxAnisotropy);
    if (anisotropy > 1 && !options.takesAnisotropy()) {
        throw std::invalid_argument("Anisotropic filtering takes the filter \"linear\", also for \"minFilter\" and \"mipFilter\", and mipmaps.");
    }

    if (!(options.minLod >= 0.0F) || !(options.minLod <= options.maxLod)) {
        throw std::invalid_argument("The levels of detail of a texture run from \"minLod\" up to \"maxLod\", from 0 on.");
    }

    if (options.lodBias != 0.0F && capabilities.maxLodBias == 0.0F) {
        throw UnsupportedError(std::format("The graphics API \"{}\" of this device takes no bias of the level of detail.", api));
    }

    if (!(std::abs(options.lodBias) <= capabilities.maxLodBias) && options.lodBias != 0.0F) {
        throw UnsupportedError(std::format("The bias of the level of detail of a texture lies within {} on this device, not {}.", capabilities.maxLodBias, options.lodBias));
    }

    const bool border = options.wrapU == Texture::Wrap::Border || options.wrapV == Texture::Wrap::Border || options.wrapW == Texture::Wrap::Border;
    if (border && !capabilities.borderColors) {
        throw UnsupportedError(std::format("The graphics API \"{}\" of this device reads no border color, so its textures take no wrap \"border\".", api));
    }
}

gpu::Device::Filter SamplerCache::toFilter(Texture::Filter filter) noexcept {
    return filter == Texture::Filter::Nearest ? gpu::Device::Filter::Nearest : gpu::Device::Filter::Linear;
}

} // namespace haylen::graphics
