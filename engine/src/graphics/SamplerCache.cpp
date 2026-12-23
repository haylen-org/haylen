#include "graphics/SamplerCache.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>
#include <string_view>

namespace haylen::graphics {

SamplerCache::~SamplerCache() {
    for (const auto& [options, sampler] : samplers) {
        gpu->destroy(sampler);
    }
}

// A sampler asked for without mipmaps, such as the one of a render target, reads only the image itself, since the textures that keep mipmaps settle them when they are made. The options reach here checked against the device, with their anisotropy settled. The color space tells what the values mean and the copy of the content and the notice what a lost device leaves behind, not how the values are read, so textures that differ in them alone share their samplers.
gpu::Device::Sampler SamplerCache::get(Texture::Options options) {
    options.mipmaps = options.mipmaps.value_or(false);
    options.minFilter = options.getMinFilter();
    options.mipFilter = *options.mipmaps ? options.getMipFilter() : Texture::Filter::Nearest;
    options.anisotropy = options.anisotropy.value_or(1);
    options.colorSpace.reset();
    options.keepContent = true;
    options.announcesLoss = true;
    const auto found = std::ranges::find(samplers, options, &std::pair<Texture::Options, gpu::Device::Sampler>::first);
    if (found != samplers.end()) {
        return found->second;
    }

    const gpu::Device::Sampler sampler = gpu->makeSampler(describe(options));
    samplers.emplace_back(options, sampler);
    return sampler;
}

gpu::Device::SamplerDesc SamplerCache::describe(const Texture::Options& options) noexcept {
    return {
        .minification = toFilter(*options.minFilter),
        .magnification = toFilter(options.filter),
        .mipmap = toFilter(*options.mipFilter),
        .wrapU = toWrap(options.wrapU),
        .wrapV = toWrap(options.wrapV),
        .wrapW = toWrap(options.wrapW),
        .minLod = options.minLod,
        .maxLod = options.maxLod,
        .lodBias = options.lodBias,
        .maxAnisotropy = options.anisotropy.value_or(1),
        .borderColor = toBorderColor(options.borderColor),
    };
}

void SamplerCache::restore(gpu::Device& replacement) {
    gpu = &replacement;
    for (const auto& [options, sampler] : samplers) {
        gpu::Device::SamplerDesc desc = describe(options);
        desc.kept = sampler;
        static_cast<void>(gpu->makeSampler(desc));
    }
}

Texture::Options SamplerCache::settle(Texture::Options options) const {
    const gpu::Device::Capabilities& capabilities = gpu->getCapabilities();
    const std::string_view api = core::EnumNames<gpu::Api>::name(gpu->getApi());
    const bool mipmaps = options.mipmaps.value_or(false);
    const bool linear = options.filter == Texture::Filter::Linear && options.getMinFilter() == Texture::Filter::Linear && options.getMipFilter() == Texture::Filter::Linear;
    options.anisotropy = options.anisotropy.value_or(linear && mipmaps ? capabilities.maxAnisotropy : 1);

    const int anisotropy = *options.anisotropy;
    if (anisotropy < 1 || anisotropy > capabilities.maxAnisotropy) {
        throw std::invalid_argument(std::format("The texture option \"anisotropy\" takes from 1 to {} samples on this device, not {}.", capabilities.maxAnisotropy, anisotropy));
    }

    if (anisotropy > 1 && !(linear && mipmaps)) {
        throw std::invalid_argument("Anisotropic filtering takes the filter \"linear\", also for \"minFilter\" and \"mipFilter\", and mipmaps.");
    }

    if (!(options.minLod >= 0.0F) || !(options.minLod <= options.maxLod)) {
        throw std::invalid_argument("The levels of detail of a texture run from \"minLod\" up to \"maxLod\", from 0 on.");
    }

    if (options.lodBias != 0.0F && capabilities.maxLodBias == 0.0F) {
        throw std::invalid_argument(std::format("The graphics API \"{}\" of this device takes no bias of the level of detail.", api));
    }

    if (!(std::abs(options.lodBias) <= capabilities.maxLodBias) && options.lodBias != 0.0F) {
        throw std::invalid_argument(std::format("The bias of the level of detail of a texture lies within {} on this device, not {}.", capabilities.maxLodBias, options.lodBias));
    }

    const bool border = options.wrapU == Texture::Wrap::Border || options.wrapV == Texture::Wrap::Border || options.wrapW == Texture::Wrap::Border;
    if (border && !capabilities.borderColors) {
        throw std::invalid_argument(std::format("The graphics API \"{}\" of this device reads no border color, so its textures take no wrap \"border\".", api));
    }

    return options;
}

gpu::Device::Filter SamplerCache::toFilter(Texture::Filter filter) noexcept {
    return filter == Texture::Filter::Nearest ? gpu::Device::Filter::Nearest : gpu::Device::Filter::Linear;
}

gpu::Device::BorderColor SamplerCache::toBorderColor(Texture::BorderColor color) noexcept {
    switch (color) {
    case Texture::BorderColor::TransparentBlack:
        return gpu::Device::BorderColor::TransparentBlack;
    case Texture::BorderColor::OpaqueBlack:
        return gpu::Device::BorderColor::OpaqueBlack;
    case Texture::BorderColor::OpaqueWhite:
        return gpu::Device::BorderColor::OpaqueWhite;
    }

    return gpu::Device::BorderColor::TransparentBlack;
}

gpu::Device::Wrap SamplerCache::toWrap(Texture::Wrap wrap) noexcept {
    switch (wrap) {
    case Texture::Wrap::Clamp:
        return gpu::Device::Wrap::ClampToEdge;
    case Texture::Wrap::Repeat:
        return gpu::Device::Wrap::Repeat;
    case Texture::Wrap::Mirror:
        return gpu::Device::Wrap::MirroredRepeat;
    case Texture::Wrap::Border:
        return gpu::Device::Wrap::ClampToBorder;
    }

    return gpu::Device::Wrap::ClampToEdge;
}

} // namespace haylen::graphics
