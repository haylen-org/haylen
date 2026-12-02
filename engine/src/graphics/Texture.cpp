#include "haylen/graphics/Texture.hpp"

#include <algorithm>

#include "gpu/ImageInfo.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics {

const std::array<std::pair<std::string_view, Texture::Filter>, 2> Texture::kFilterNames{{{"nearest", Filter::Nearest}, {"linear", Filter::Linear}}};
const std::array<std::pair<std::string_view, Texture::Wrap>, 4> Texture::kWrapNames{{{"clamp", Wrap::Clamp}, {"repeat", Wrap::Repeat}, {"mirror", Wrap::Mirror}, {"border", Wrap::Border}}};
const std::array<std::pair<std::string_view, Texture::BorderColor>, 3> Texture::kBorderColorNames{{{"transparentBlack", BorderColor::TransparentBlack}, {"opaqueBlack", BorderColor::OpaqueBlack}, {"opaqueWhite", BorderColor::OpaqueWhite}}};
const std::array<std::pair<std::string_view, Texture::ColorSpace>, 3> Texture::kColorSpaceNames{{{"srgb", ColorSpace::Srgb}, {"displayP3", ColorSpace::DisplayP3}, {"linear", ColorSpace::Linear}}};

std::optional<Texture::Filter> Texture::filterFromName(std::string_view name) noexcept {
    const auto found = std::ranges::find(kFilterNames, name, &std::pair<std::string_view, Filter>::first);
    return found != kFilterNames.end() ? std::optional(found->second) : std::nullopt;
}

std::string_view Texture::filterName(Filter value) noexcept {
    return std::ranges::find(kFilterNames, value, &std::pair<std::string_view, Filter>::second)->first;
}

std::optional<Texture::Wrap> Texture::wrapFromName(std::string_view name) noexcept {
    const auto found = std::ranges::find(kWrapNames, name, &std::pair<std::string_view, Wrap>::first);
    return found != kWrapNames.end() ? std::optional(found->second) : std::nullopt;
}

std::string_view Texture::wrapName(Wrap value) noexcept {
    return std::ranges::find(kWrapNames, value, &std::pair<std::string_view, Wrap>::second)->first;
}

std::optional<Texture::BorderColor> Texture::borderColorFromName(std::string_view name) noexcept {
    const auto found = std::ranges::find(kBorderColorNames, name, &std::pair<std::string_view, BorderColor>::first);
    return found != kBorderColorNames.end() ? std::optional(found->second) : std::nullopt;
}

std::string_view Texture::borderColorName(BorderColor value) noexcept {
    return std::ranges::find(kBorderColorNames, value, &std::pair<std::string_view, BorderColor>::second)->first;
}

std::optional<Texture::ColorSpace> Texture::colorSpaceFromName(std::string_view name) noexcept {
    const auto found = std::ranges::find(kColorSpaceNames, name, &std::pair<std::string_view, ColorSpace>::first);
    return found != kColorSpaceNames.end() ? std::optional(found->second) : std::nullopt;
}

std::string_view Texture::colorSpaceName(ColorSpace value) noexcept {
    return std::ranges::find(kColorSpaceNames, value, &std::pair<std::string_view, ColorSpace>::second)->first;
}

std::string_view Texture::typeName(gpu::Device::TextureType value) noexcept {
    return std::ranges::find(gpu::Device::kTextureTypeNames, value, &std::pair<std::string_view, gpu::Device::TextureType>::second)->first;
}

int Texture::getWidth() const noexcept {
    return resource ? resource->getWidth() : 0;
}

int Texture::getHeight() const noexcept {
    return resource ? resource->getHeight() : 0;
}

math::Vec2 Texture::getSize() const noexcept {
    return {static_cast<float>(getWidth()), static_cast<float>(getHeight())};
}

std::uint32_t Texture::getId() const noexcept {
    return resource ? resource->getId() : 0;
}

Texture::Options Texture::getOptions() const noexcept {
    return resource ? resource->getOptions() : Options{};
}

gpu::Device::PixelFormat Texture::getFormat() const noexcept {
    return resource ? resource->getFormat() : gpu::Device::PixelFormat::Rgba8;
}

Texture::ColorSpace Texture::getColorSpace() const noexcept {
    return resource ? resource->getOptions().colorSpace.value_or(ColorSpace::Srgb) : ColorSpace::Srgb;
}

bool Texture::isSampledEncoded() const noexcept {
    return resource != nullptr && getColorSpace() == ColorSpace::Srgb && !gpu::ImageInfo::isSrgb(getFormat());
}

gpu::Device::TextureType Texture::getType() const noexcept {
    return resource ? resource->getType() : gpu::Device::TextureType::Flat;
}

int Texture::getLayers() const noexcept {
    return resource && resource->getType() != gpu::Device::TextureType::Volume ? resource->getLayers() : 1;
}

int Texture::getDepth() const noexcept {
    return resource && resource->getType() == gpu::Device::TextureType::Volume ? resource->getLayers() : 1;
}

int Texture::getMipLevels() const noexcept {
    return resource ? resource->getMipLevels() : 1;
}

bool Texture::isView() const noexcept {
    return resource && resource->isView();
}

std::string_view Texture::getLabel() const noexcept {
    return resource ? resource->getLabel() : std::string_view();
}

} // namespace haylen::graphics
