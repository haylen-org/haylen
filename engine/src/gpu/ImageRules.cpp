#include "gpu/ImageRules.hpp"

#include <algorithm>
#include <cstddef>
#include <string>

#include "gpu/ImageInfo.hpp"
#include "haylen/gpu/ContractError.hpp"

namespace haylen::gpu {

ImageRules::Description ImageRules::check(const Device::ImageDesc& desc, const Device::Capabilities& capabilities) {
    checkShape(desc, capabilities);
    checkKind(desc, capabilities);

    if (desc.kind == Device::ImageKind::Texture) {
        checkLevels(desc);
    }

    return {.type = desc.type, .width = desc.width, .height = desc.height, .layers = desc.layers, .mipLevels = desc.mipLevels, .sampleCount = desc.sampleCount, .format = desc.format, .kind = desc.kind, .transient = desc.transient, .label = std::string(desc.label)};
}

ImageRules::Description ImageRules::checkExternal(const Device::ExternalImage& desc, const Device::Capabilities& capabilities) {
    const bool framebuffer = desc.kind == Device::ExternalImage::Kind::Framebuffer;
    if (!capabilities.externalImages || (framebuffer && !capabilities.externalFramebuffers) || desc.handle == 0) {
        throw ContractError(ContractError::Rule::Image);
    }

    if (desc.foveation != 0 && (!capabilities.foveatedImages || framebuffer)) {
        throw ContractError(ContractError::Rule::Image);
    }

    if (desc.width < 1 || desc.height < 1 || desc.width > capabilities.maxImageSize || desc.height > capabilities.maxImageSize) {
        throw ContractError(ContractError::Rule::Image);
    }

    if (desc.layers < 1 || desc.layer < 0 || desc.layer >= desc.layers || !capabilities.getFormat(desc.format).render) {
        throw ContractError(ContractError::Rule::Image);
    }

    const bool depth = ImageInfo::isDepth(desc.format);
    if (framebuffer && (depth || desc.layers != 1)) {
        throw ContractError(ContractError::Rule::Image);
    }

    const bool cube = desc.kind == Device::ExternalImage::Kind::Cube;
    if (cube && (depth || desc.layers != 6 || desc.width != desc.height)) {
        throw ContractError(ContractError::Rule::Image);
    }

    const Device::ImageKind kind = depth ? Device::ImageKind::DepthStencil : Device::ImageKind::RenderTarget;
    return {.width = desc.width, .height = desc.height, .format = desc.format, .kind = kind, .external = true, .framebuffer = framebuffer, .label = std::string(desc.label)};
}

void ImageRules::checkNative(const Device::ExternalImage& desc, const NativeTexture& texture) {
    if (!texture.sameFormat || texture.layers < desc.layers) {
        throw ContractError(ContractError::Rule::Image);
    }

    const bool foveated = desc.foveation != 0;
    const bool sized = foveated ? texture.screenWidth == desc.width && texture.screenHeight == desc.height && texture.width >= texture.shadedWidth && texture.height >= texture.shadedHeight : texture.width == desc.width && texture.height == desc.height;
    if (!sized) {
        throw ContractError(ContractError::Rule::Image);
    }
}

void ImageRules::refuseExternal() {
    throw ContractError(ContractError::Rule::Image);
}

void ImageRules::refuseFrame() {
    throw ContractError(ContractError::Rule::Image);
}

// The planes of video hold their chroma at half the width and height of their luma, so a frame of video has an even size. Only a buffer of Android, whose device converts it with the colors that the driver picks where its producer names none, leaves the matrix or the range of its video unknown.
ImageRules::Description ImageRules::checkFrame(const Device::ExternalFrame& frame, const Device::Capabilities& capabilities) {
    using Frame = Device::ExternalFrame;
    const bool dmaBuf = frame.kind == FrameKind::DmaBuf;
    const bool video = Frame::isVideo(frame.format);
    if (!capabilities.hasFrameImport(frame.kind) || !capabilities.hasFrameFormat(frame.format) || frame.handle == 0) {
        throw ContractError(ContractError::Rule::Image);
    }

    if (frame.width < 1 || frame.height < 1 || frame.width > capabilities.maxImageSize || frame.height > capabilities.maxImageSize) {
        throw ContractError(ContractError::Rule::Image);
    }

    if ((video && (frame.width % 2 != 0 || frame.height % 2 != 0)) || (frame.kind == FrameKind::HardwareBuffer && frame.format == FrameFormat::Bgra8)) {
        throw ContractError(ContractError::Rule::Image);
    }

    if (video && frame.kind != FrameKind::HardwareBuffer && (frame.matrix == ColorMatrix::Unknown || frame.range == ColorRange::Unknown)) {
        throw ContractError(ContractError::Rule::Image);
    }

    const bool fenced = frame.kind == FrameKind::HardwareBuffer || frame.kind == FrameKind::SharedHandle || dmaBuf;
    if (frame.fence < -1 || (!fenced && frame.fence != -1) || frame.chromaHandle < -1 || (frame.chromaHandle != -1 && (!dmaBuf || !video))) {
        throw ContractError(ContractError::Rule::Image);
    }

    // The rows of a DMA-BUF hold four bytes a pixel of color, one or two bytes a pixel of luma and as many bytes a pixel of chroma at half the width.
    const std::uint32_t texel = frame.format == FrameFormat::P010 ? 2U : (video ? 1U : 4U);
    const std::uint32_t rowBytes = static_cast<std::uint32_t>(frame.width) * texel;
    if (dmaBuf && (frame.stride < rowBytes || (video && frame.chromaStride < rowBytes))) {
        throw ContractError(ContractError::Rule::Image);
    }

    const Device::PixelFormat format = frame.format == FrameFormat::Bgra8 ? Device::PixelFormat::Bgra8 : Device::PixelFormat::Rgba8;
    return {.width = frame.width, .height = frame.height, .format = format, .kind = Device::ImageKind::Texture, .frame = true, .frameFormat = frame.format, .frameMatrix = frame.matrix, .frameRange = frame.range};
}

ImageRules::Description ImageRules::checkView(const Description& image, const Device::ViewDesc& desc, const Device::Capabilities& capabilities) {
    if (!capabilities.imageViews || image.isView() || image.kind == Device::ImageKind::ShadingRate || image.sampleCount != 1 || image.transient || image.external || image.frame) {
        throw ContractError(ContractError::Rule::View);
    }

    const bool faces = desc.type == Device::TextureType::Array && (image.type == Device::TextureType::Cube || image.type == Device::TextureType::CubeArray);
    if (desc.type != image.type && !faces) {
        throw ContractError(ContractError::Rule::View);
    }

    if (desc.baseMipLevel < 0 || desc.mipLevels < 1 || desc.baseMipLevel + desc.mipLevels > image.mipLevels) {
        throw ContractError(ContractError::Rule::View);
    }

    checkViewLayers(image, desc);

    const ImageInfo::Extent base = image.getLevelExtent(desc.baseMipLevel);
    const int layers = desc.type == Device::TextureType::Volume ? base.depth : desc.layers;
    return {.type = desc.type, .width = base.width, .height = base.height, .layers = layers, .mipLevels = desc.mipLevels, .sampleCount = 1, .format = image.format, .kind = image.kind, .viewed = desc.image, .baseMipLevel = desc.baseMipLevel, .baseLayer = desc.baseLayer, .label = std::string(desc.label)};
}

// A flat view takes the one layer of its image, a cube view six faces, a cube array view whole cubes and a volume view every slice, while an array view takes any layers its image holds.
void ImageRules::checkViewLayers(const Description& image, const Device::ViewDesc& desc) {
    const bool inside = desc.baseLayer >= 0 && desc.layers >= 1 && desc.baseLayer + desc.layers <= image.layers;
    bool fits = inside;
    switch (desc.type) {
    case Device::TextureType::Flat:
        fits = desc.baseLayer == 0 && desc.layers == 1;
        break;
    case Device::TextureType::Array:
        break;
    case Device::TextureType::Volume:
        fits = desc.baseLayer == 0 && desc.layers == image.layers;
        break;
    case Device::TextureType::Cube:
        fits = desc.baseLayer == 0 && desc.layers == 6;
        break;
    case Device::TextureType::CubeArray:
        fits = inside && desc.baseLayer % 6 == 0 && desc.layers % 6 == 0;
        break;
    }

    if (!fits) {
        throw ContractError(ContractError::Rule::View);
    }
}

void ImageRules::checkWrite(const Description& image, const Device::ImageWrite& write) {
    if (image.isView() || image.kind != Device::ImageKind::Dynamic || ImageInfo::isCompressed(image.format) || write.mipLevel < 0 || write.mipLevel >= image.mipLevels) {
        throw ContractError(ContractError::Rule::ImageWrite);
    }

    const ImageInfo::Extent level = image.getLevelExtent(write.mipLevel);
    const Device::Region& region = write.region;
    const bool inside = region.x >= 0 && region.y >= 0 && region.width > 0 && region.height > 0 && region.x + region.width <= level.width && region.y + region.height <= level.height;
    if (!inside || write.layer < 0 || write.layer >= level.depth) {
        throw ContractError(ContractError::Rule::ImageWrite);
    }

    if (write.pixels.size() != ImageInfo::getRegionBytes(image.format, region.width, region.height)) {
        throw ContractError(ContractError::Rule::ImageWrite);
    }
}

std::span<const Device::ImageWrite>::iterator ImageRules::findRepeatedWrite(std::span<const Device::ImageWrite> writes) noexcept {
    for (auto write = writes.begin(); write != writes.end(); ++write) {
        // clang-format off
        const auto overlaps = [&write](const Device::ImageWrite& earlier) {
            const bool sameLayer = earlier.image == write->image && earlier.mipLevel == write->mipLevel && earlier.layer == write->layer;
            return sameLayer && !earlier.region.intersected(write->region).isEmpty();
        };
        // clang-format on
        if (std::any_of(writes.begin(), write, overlaps)) {
            return write;
        }
    }

    return writes.end();
}

void ImageRules::checkBlocks(const BufferRules::Description& source, std::size_t offset, const Description& image, int mipLevel, int layer, const Device::Capabilities& capabilities) {
    const bool taken = image.kind == Device::ImageKind::ShadingRate || (image.kind == Device::ImageKind::Dynamic && capabilities.getFormat(image.format).blockCopies);
    if (image.isView() || !taken || mipLevel < 0 || mipLevel >= image.mipLevels || layer < 0 || layer >= image.layers) {
        throw ContractError(ContractError::Rule::ImageWrite);
    }

    const ImageInfo::Extent level = image.getLevelExtent(mipLevel);
    const std::size_t size = ImageInfo::getBlockCopyBytes(image.format, level.width, level.height);
    const bool holds = offset <= source.size && size <= source.size - offset;
    if (!source.usage.storage || !source.usage.copySource || offset % Device::kBlockOffsetAlignment != 0 || !holds) {
        throw ContractError(ContractError::Rule::ImageWrite);
    }
}

void ImageRules::checkMipmaps(const Description& image, const Device::Capabilities& capabilities) {
    const bool generates = image.kind == Device::ImageKind::Dynamic || image.kind == Device::ImageKind::RenderTarget || image.kind == Device::ImageKind::Storage;
    if (image.isView() || image.external || !generates || image.mipLevels < 2 || image.sampleCount != 1 || !capabilities.getFormat(image.format).mipmaps) {
        throw ContractError(ContractError::Rule::Mipmaps);
    }
}

void ImageRules::checkStorage(const Description& image, int mipLevel, const ProgramSlots::StorageImage& slot) {
    if (image.isView() || image.kind != Device::ImageKind::Storage || image.type != slot.type || image.format != slot.format || mipLevel < 0 || mipLevel >= image.mipLevels) {
        throw ContractError(ContractError::Rule::Bindings);
    }
}

void ImageRules::checkSampled(const Description& image, const ProgramSlots::Texture& slot, const Device::Capabilities& capabilities) {
    if (image.transient || image.external || image.kind == Device::ImageKind::ShadingRate || image.type != slot.type || (image.sampleCount > 1) != slot.multisampled) {
        throw ContractError(ContractError::Rule::Bindings);
    }

    const Device::FormatSupport& support = capabilities.getFormat(image.format);
    if (slot.multisampled && (support.sampledCounts & static_cast<unsigned>(image.sampleCount)) == 0) {
        throw ContractError(ContractError::Rule::Bindings);
    }

    if ((slot.sampleType == Device::SampleType::Depth) != ImageInfo::isDepth(image.format)) {
        throw ContractError(ContractError::Rule::Bindings);
    }

    if (slot.sampleType == Device::SampleType::Float && !support.filter) {
        throw ContractError(ContractError::Rule::Bindings);
    }
}

void ImageRules::checkReadback(const Description& image, int width, int height) {
    if (image.isView() || image.kind != Device::ImageKind::RenderTarget || image.sampleCount != 1 || image.transient || image.external || ImageInfo::isDepth(image.format)) {
        throw ContractError(ContractError::Rule::Readback);
    }

    if (width < 1 || height < 1 || width > image.width || height > image.height) {
        throw ContractError(ContractError::Rule::Readback);
    }
}

bool ImageRules::reaches(Device::Image sampled, const Description& description, Device::Image image, int mipLevel, int layer) noexcept {
    const Device::Image viewed = description.isView() ? description.viewed : sampled;
    if (viewed != image || mipLevel < description.baseMipLevel || mipLevel >= description.baseMipLevel + description.mipLevels) {
        return false;
    }

    return description.type == Device::TextureType::Volume || (layer >= description.baseLayer && layer < description.baseLayer + description.layers);
}

// A flat image and the layers of an array take the largest image, a volume the largest volume along its width, height and slices, a cube six square faces of the largest cube, and a cube array on a device that has them six such faces for each of its cubes within the most layers of an array.
void ImageRules::checkShape(const Device::ImageDesc& desc, const Device::Capabilities& capabilities) {
    int largest = capabilities.maxImageSize;
    bool layers = desc.layers == 1;
    switch (desc.type) {
    case Device::TextureType::Flat:
        break;
    case Device::TextureType::Array:
        layers = desc.layers >= 1 && desc.layers <= capabilities.maxArrayLayers;
        break;
    case Device::TextureType::Volume:
        largest = capabilities.maxVolumeSize;
        layers = desc.layers >= 1 && desc.layers <= capabilities.maxVolumeSize;
        break;
    case Device::TextureType::Cube:
        largest = capabilities.maxCubeSize;
        layers = desc.layers == 6 && desc.width == desc.height;
        break;
    case Device::TextureType::CubeArray:
        largest = capabilities.maxCubeSize;
        layers = capabilities.cubeArrays && desc.layers >= 6 && desc.layers % 6 == 0 && desc.layers <= capabilities.maxArrayLayers && desc.width == desc.height;
        break;
    }

    if (desc.width < 1 || desc.height < 1 || desc.width > largest || desc.height > largest || !layers) {
        throw ContractError(ContractError::Rule::Image);
    }

    if (desc.mipLevels < 1 || desc.mipLevels > ImageInfo::getMaxMipLevels(desc)) {
        throw ContractError(ContractError::Rule::Image);
    }

    if (desc.sampleCount != 1 && (desc.type != Device::TextureType::Flat || desc.mipLevels != 1 || !capabilities.takesSamples(desc.format, desc.sampleCount))) {
        throw ContractError(ContractError::Rule::Image);
    }
}

// Depth formats belong to depth stencil images alone, which are no volume since no graphics API has depth volumes, a storage image is flat, an array or a volume of one sample in a format that the device writes, block compressed formats to textures, and to dynamic images where the device copies blocks into them, that are no volume and whose sides hold whole blocks, only textures come with pixels, only attachments take samples and are transient, a transient image is flat with one mip level and one layer, as the memory of the tiles of a pass holds it, and the format is one the device makes images of that kind in.
void ImageRules::checkKind(const Device::ImageDesc& desc, const Device::Capabilities& capabilities) {
    if (ImageInfo::isDepth(desc.format) != (desc.kind == Device::ImageKind::DepthStencil)) {
        throw ContractError(ContractError::Rule::Image);
    }

    if (desc.kind == Device::ImageKind::DepthStencil && desc.type == Device::TextureType::Volume) {
        throw ContractError(ContractError::Rule::Image);
    }

    if (ImageInfo::isCompressed(desc.format)) {
        const ImageInfo::Block block = ImageInfo::getBlock(desc.format);
        const bool taken = desc.kind == Device::ImageKind::Texture || (desc.kind == Device::ImageKind::Dynamic && capabilities.getFormat(desc.format).blockCopies);
        if (!taken || desc.type == Device::TextureType::Volume || desc.width % block.width != 0 || desc.height % block.height != 0) {
            throw ContractError(ContractError::Rule::Image);
        }
    }

    if (desc.kind != Device::ImageKind::Texture && !desc.levels.empty()) {
        throw ContractError(ContractError::Rule::Image);
    }

    if (desc.sampleCount > 1 && (desc.kind == Device::ImageKind::Texture || desc.kind == Device::ImageKind::Dynamic || desc.kind == Device::ImageKind::Storage)) {
        throw ContractError(ContractError::Rule::Image);
    }

    // The bytes of the shading rates are one flat level of one sample, whatever tile the device has.
    const bool rates = capabilities.shadingRateTile > 0 && desc.type == Device::TextureType::Flat && desc.mipLevels == 1 && desc.sampleCount == 1 && desc.format == Device::PixelFormat::R8;
    if (desc.kind == Device::ImageKind::ShadingRate && !rates) {
        throw ContractError(ContractError::Rule::Image);
    }

    // Compute programs write a storage image through a slot of a flat, array or volume type, in a format that the device writes.
    const bool storageType = desc.type == Device::TextureType::Flat || desc.type == Device::TextureType::Array || desc.type == Device::TextureType::Volume;
    if (desc.kind == Device::ImageKind::Storage && (!capabilities.compute || !storageType || !capabilities.getFormat(desc.format).storage)) {
        throw ContractError(ContractError::Rule::Image);
    }

    const bool attachment = desc.kind == Device::ImageKind::RenderTarget || desc.kind == Device::ImageKind::DepthStencil;
    if (desc.transient && (!attachment || desc.type != Device::TextureType::Flat || desc.mipLevels != 1)) {
        throw ContractError(ContractError::Rule::Image);
    }

    const Device::FormatSupport& support = capabilities.getFormat(desc.format);
    if (!(attachment ? support.render : support.sample)) {
        throw ContractError(ContractError::Rule::Image);
    }
}

void ImageRules::checkLevels(const Device::ImageDesc& desc) {
    if (desc.levels.size() != static_cast<std::size_t>(desc.mipLevels)) {
        throw ContractError(ContractError::Rule::Image);
    }

    for (std::size_t level = 0; level < desc.levels.size(); ++level) {
        if (desc.levels[level].size() != ImageInfo::getLevelBytes(desc, static_cast<int>(level))) {
            throw ContractError(ContractError::Rule::Image);
        }
    }
}

} // namespace haylen::gpu
