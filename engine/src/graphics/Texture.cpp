#include "haylen/graphics/Texture.hpp"

#include <algorithm>

#include "gpu/ImageInfo.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics {

std::string_view Texture::typeName(gpu::Device::TextureType value) noexcept {
    return core::EnumNames<gpu::Device::TextureType>::name(value);
}

void Texture::describe(core::TypeBuilder<Texture>& type) {
    type.name("Texture").validity<&Texture::isValid>();
    type.property<&Texture::getWidth>("width", {.unit = "pixels"}).property<&Texture::getHeight>("height", {.unit = "pixels"});
    type.property<&Texture::getLayers>("layers").property<&Texture::getDepth>("depth").property<&Texture::getMipLevels>("mipLevels");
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

int Texture::getLevelLayers(int mipLevel) const noexcept {
    return resource && resource->getType() == gpu::Device::TextureType::Volume ? std::max(1, resource->getLayers() >> mipLevel) : getLayers();
}

int Texture::getDepth() const noexcept {
    return resource && resource->getType() == gpu::Device::TextureType::Volume ? resource->getLayers() : 1;
}

int Texture::getMipLevels() const noexcept {
    return resource ? resource->getMipLevels() : 1;
}

bool Texture::isOpaque() const noexcept {
    return resource && resource->isOpaque();
}

bool Texture::isStreamed() const noexcept {
    return resource && resource->isStreamed();
}

int Texture::getLoadedLevel() const noexcept {
    return resource ? resource->getLoadedLevel() : 0;
}

bool Texture::isView() const noexcept {
    return resource && resource->isView();
}

bool Texture::isStorage() const noexcept {
    return resource && resource->isStorage();
}

std::string_view Texture::getPath() const noexcept {
    return resource ? resource->getPath() : std::string_view();
}

std::string_view Texture::getLabel() const noexcept {
    return resource ? resource->getLabel() : std::string_view();
}

} // namespace haylen::graphics
