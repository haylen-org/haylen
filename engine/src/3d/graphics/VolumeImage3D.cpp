#include "3d/graphics/VolumeImage3D.hpp"

#include <array>
#include <cstddef>
#include <span>
#include <utility>

#include "haylen/gpu/Device.hpp"

namespace haylen::graphics3d {

VolumeImage3D::VolumeImage3D(std::shared_ptr<const VolumeData3D> shown) noexcept : data(std::move(shown)) {}

void VolumeImage3D::make(graphics::Device& device, bool dynamic) {
    const VolumeData3D::Size size = data->getSize();
    const std::array<std::span<const std::byte>, 1> levels{data->getBytes()};
    const graphics::Device::TextureData values{
        .type = gpu::Device::TextureType::Volume,
        .width = size.width,
        .height = size.height,
        .depth = size.depth,
        .format = data->getFormat() == VolumeData3D::Format::Byte ? gpu::Device::PixelFormat::R8 : gpu::Device::PixelFormat::R16Float,
        .levels = levels,
    };
    const graphics::Texture::Options options{.filter = graphics::Texture::Filter::Linear, .mipmaps = false, .colorSpace = graphics::Texture::ColorSpace::Linear, .keepContent = false, .announcesLoss = false};
    texture = dynamic ? device.createDynamicTexture(values, options) : device.createTexture(values, options);
    changes = dynamic;
    version = data->getVersion();
}

void VolumeImage3D::send(graphics::Device& device) {
    if (!texture.isValid()) {
        make(device, false);
        return;
    }

    if (version == data->getVersion()) {
        return;
    }

    if (!changes) {
        make(device, true);
        return;
    }

    const VolumeData3D::Size size = data->getSize();
    for (int slice = 0; slice < size.depth; ++slice) {
        if (data->getSliceVersion(slice) > version) {
            const std::span<const std::byte> values = data->getSliceBytes(slice);
            device.updateTexture(texture, slice, std::span(reinterpret_cast<const std::uint8_t*>(values.data()), values.size()), {.x = 0, .y = 0, .width = size.width, .height = size.height});
        }
    }

    version = data->getVersion();
}

void VolumeImage3D::write(graphics::Device&) {
    texture = {};
}

} // namespace haylen::graphics3d
