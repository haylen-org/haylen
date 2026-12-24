#pragma once

#include <cstddef>
#include <span>
#include <string>
#include <utility>

#include "gpu/BufferRules.hpp"
#include "gpu/ImageInfo.hpp"
#include "gpu/ProgramSlots.hpp"
#include "haylen/gpu/ContractError.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::gpu {

// The checks of images and their views against the contract and the capabilities of a device, which every device runs: the type, size, layers, mip levels, samples, format and kind of an image with the pixels of every level of a texture, the images of owners outside the device, the ranges of views, the writes into mip levels and layers of dynamic images, the images that generate their mip levels, and the parts of an image that a draw samples. A description that passes fits the device, so only a device that has no room for the image refuses it after.
class ImageRules final {
  public:
    // What a device keeps of an image or a view to check how it is used: its type, the size of its first mip level, its layers, mip levels, samples, format and kind, whether it is transient, whether an owner outside the device keeps it to draw into, whether it is the framebuffer of such an owner, whether it is a frame of a buffer of the platform that draws sample with the format, the matrix and the range of its pixels, for a view the image it views with the first mip level and layer of its range there, and the label that its hazards name.
    struct Description {
        Device::TextureType type = Device::TextureType::Flat;
        int width = 0;
        int height = 0;
        int layers = 1;
        int mipLevels = 1;
        int sampleCount = 1;
        Device::PixelFormat format = Device::PixelFormat::Rgba8;
        Device::ImageKind kind = Device::ImageKind::Texture;
        bool transient = false;
        bool external = false;
        bool framebuffer = false;
        bool frame = false;
        FrameFormat frameFormat = FrameFormat::Rgba8;
        ColorMatrix frameMatrix = ColorMatrix::Unknown;
        ColorRange frameRange = ColorRange::Unknown;
        Device::Image viewed{};
        int baseMipLevel = 0;
        int baseLayer = 0;
        std::string label{};

        [[nodiscard]] bool isView() const noexcept {
            return viewed.isValid();
        }

        // Whether the image is a frame of video, whose luma and chroma lie in two planes.
        [[nodiscard]] bool isVideo() const noexcept {
            return frame && Device::ExternalFrame::isVideo(frameFormat);
        }

        [[nodiscard]] constexpr ImageInfo::Extent getLevelExtent(int level) const noexcept {
            return ImageInfo::getLevelExtent(type, width, height, layers, level);
        }
    };

    // What the graphics API tells of the texture of an owner outside the device: its size, its layers, whether its format is the one of the description, and for a texture with foveation the size of the screen of its rate map and the size of the pixels that the rate map shades.
    struct NativeTexture {
        int width = 0;
        int height = 0;
        int layers = 0;
        bool sameFormat = false;
        int screenWidth = 0;
        int screenHeight = 0;
        int shadedWidth = 0;
        int shadedHeight = 0;
    };

    ImageRules() = delete;

    // Throws `ContractError` of the rule `Image` for a description that breaks the contract or reaches past the capabilities, and returns what a device keeps of it.
    [[nodiscard]] static Description check(const Device::ImageDesc& desc, const Device::Capabilities& capabilities);

    // Throws `ContractError` of the rule `Image` for an image of an owner outside the device that the device does not draw into, without a handle, of a size the device does not draw, of a layer outside its layers, of a format the device draws no attachment of, or a framebuffer of a depth format or of layers, and returns what a device keeps of it, a render target or a depth stencil image of one mip level that the device draws into.
    [[nodiscard]] static Description checkExternal(const Device::ExternalImage& desc, const Device::Capabilities& capabilities);

    // Throws `ContractError` of the rule `Image` for a texture of an owner outside the device that differs from its description: of another format, of fewer layers, of another size, or with a foveation whose screen is not the size of the description or that shades more pixels than the texture holds.
    static void checkNative(const Device::ExternalImage& desc, const NativeTexture& texture);

    // Throws `ContractError` of the rule `Image` for an image of an owner outside a device that has no `externalImages`.
    [[noreturn]] static void refuseExternal();

    // Throws `ContractError` of the rule `Image` for a frame of a buffer of the platform on a device that imports none.
    [[noreturn]] static void refuseFrame();

    // Throws `ContractError` of the rule `Image` for a frame of a kind or a format that the device does not import, without a handle, of a size the device does not sample, of video of an odd size, in `Bgra8` from a hardware buffer of Android, which holds none, with a fence where its kind has none, with a chroma handle that is no plane of a DMA-BUF of video, or a DMA-BUF whose rows are shorter than its width, and returns what a device keeps of it, a texture of one mip level that draws sample and that nothing views, writes or draws into.
    [[nodiscard]] static Description checkFrame(const Device::ExternalFrame& frame, const Device::Capabilities& capabilities);

    // Throws `ContractError` of the rule `View` for a view that the device lacks, of an image that is a view, is multisampled, is transient, belongs to an owner outside the device or is a frame of a buffer of the platform, of another type than its image allows or of a range that the image does not hold, and returns what a device keeps of the view.
    [[nodiscard]] static Description checkView(const Description& image, const Device::ViewDesc& desc, const Device::Capabilities& capabilities);

    // Throws `ContractError` of the rule `ImageWrite` for a write into an image that is not dynamic or holds blocks, at a mip level or a layer it lacks, of a region outside that level or without a pixel, or with pixels of another size than the region.
    static void checkWrite(const Description& image, const Device::ImageWrite& write);

    // Throws `ContractError` of the rule `ImageWrite` with the hazard of a write after a write and the label of the image when two writes of one call reach the same pixel of a mip level and layer of an image, whose description `findImage` returns.
    template <typename FindImage> static void checkDistinctWrites(std::span<const Device::ImageWrite> writes, FindImage&& findImage) {
        const auto repeated = findRepeatedWrite(writes);
        if (repeated != writes.end()) {
            const Description& image = std::forward<FindImage>(findImage)(repeated->image);
            throw ContractError(ContractError::Rule::ImageWrite, ContractError::Hazard::WriteAfterWrite, {}, image.label);
        }
    }

    // Throws `ContractError` of the rule `ImageWrite` for a copy of blocks from a buffer that is no storage buffer or no copy source, from an offset that is no multiple of `Device::kBlockOffsetAlignment` or with fewer bytes after it than the rows of the level take, into an image that is neither a shading rate image nor a dynamic image of a format whose `FormatSupport::blockCopies` the device has, or at a mip level or a layer it lacks.
    static void checkBlocks(const BufferRules::Description& source, std::size_t offset, const Description& image, int mipLevel, int layer, const Device::Capabilities& capabilities);

    // Throws `ContractError` of the rule `Mipmaps` for an image that does not generate its mip levels: a view, an image of an owner outside the device, a texture, a depth stencil image, an image of one mip level or of several samples, or one of a format whose `FormatSupport::mipmaps` the device lacks.
    static void checkMipmaps(const Description& image, const Device::Capabilities& capabilities);

    // Throws `ContractError` of the rule `Bindings` for an image that the texture slot does not take: a transient image, a shading rate image or an image of an owner outside the device, which no draw samples, an image or a view of another type, a multisampled image for a slot of one sample or the reverse, a multisampled image of a format that the device does not read the samples of, a depth image for a slot that reads no depth or the reverse, and an image of a format that the device does not filter for a slot that filters.
    static void checkSampled(const Description& image, const ProgramSlots::Texture& slot, const Device::Capabilities& capabilities);

    // Throws `ContractError` of the rule `Bindings` for a storage image slot that names a view, an image that is no storage image, of another type or format than the slot, or a mip level that the image lacks.
    static void checkStorage(const Description& image, int mipLevel, const ProgramSlots::StorageImage& slot);

    // Throws `ContractError` of the rule `Readback` for a read of an image that is no color render target of one sample, is a view, is transient or belongs to an owner outside the device, or of a region without a pixel or larger than the image.
    static void checkReadback(const Description& image, int width, int height);

    // Whether a draw that samples an image or a view, whose handle and description these are, reads the mip level and the layer of an image that a pass draws or resolves into. A view reads its own range alone, and an image reads every mip level and layer. The layer of a volume is a slice, which every view of the volume reads.
    [[nodiscard]] static bool reaches(Device::Image sampled, const Description& description, Device::Image image, int mipLevel, int layer) noexcept;

  private:
    // The first write that reaches a pixel of an earlier one, or the end.
    [[nodiscard]] static std::span<const Device::ImageWrite>::iterator findRepeatedWrite(std::span<const Device::ImageWrite> writes) noexcept;

    static void checkShape(const Device::ImageDesc& desc, const Device::Capabilities& capabilities);
    static void checkKind(const Device::ImageDesc& desc, const Device::Capabilities& capabilities);
    static void checkLevels(const Device::ImageDesc& desc);
    static void checkViewLayers(const Description& image, const Device::ViewDesc& desc);
};

} // namespace haylen::gpu
