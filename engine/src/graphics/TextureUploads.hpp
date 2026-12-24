#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "gpu/RegionSweep.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics {

// The pixels of dynamic textures that changed since the last upload, which reach the GPU device in one call before the passes of each frame. The lists that an upload walks stay from upload to upload, so none of them allocates once they have grown.
class TextureUploads final {
  public:
    // Keeps the pixels of the region of a layer of a texture that changed for the next upload, out of every pixel of the layer. A layer that already waits for an upload keeps the smallest region that holds both changes, from the newer pixels.
    void stage(const std::shared_ptr<TextureResource>& resource, int layer, std::span<const std::uint8_t> pixels, gpu::Device::Region region);

    // Keeps the pixels of a region of a layer for the next upload, out of rows of the region alone that start `rowBytes` apart. What the region shares with the changes that already wait takes the newer pixels. The cost of a region follows its pixels, however many regions wait.
    void stageRegion(const std::shared_ptr<TextureResource>& resource, int layer, std::span<const std::uint8_t> pixels, std::size_t rowBytes, gpu::Device::Region region);

    // Stages every layer of a texture whose image a new device made empty again, out of the pixels of all of them one after another, with the regions that still waited for an upload on top, whose pixels are newer.
    void restage(const std::shared_ptr<TextureResource>& resource, std::span<std::uint8_t> pixels);

    // Whether every pixel of the texture still waits for an upload.
    [[nodiscard]] bool isWaitingWhole(TextureResource& resource);

    // Gives a texture what another one waits to upload, whose image it took.
    void move(TextureResource& from, const std::shared_ptr<TextureResource>& to);

    // Drops what a layer of the texture waits to upload, such as when the texture takes a new image.
    static void discard(TextureResource& resource, int layer) noexcept;

    // Adds the regions that changed to the writes of the frame, whose pixels stay until `finish`, and returns their bytes.
    std::size_t gather(std::vector<gpu::Device::ImageWrite>& writes);

    // Generates the mip levels of the textures whose GPU makes them once the device took the writes. A texture that changed for the upload before but not for this one gives its staging memory back.
    void finish(gpu::Device& gpu);

  private:
    // The patches of a layer from which on the pixels that they share leave before another one joins, so tiny regions that change the same pixels again and again hold a bounded list.
    static constexpr std::size_t kSettledPatches = 4096;

    // The rows of pixels of a region, whose first pixel is the first byte and whose rows start `rowBytes` apart.
    template <typename Byte> struct Rows {
        std::span<Byte> bytes;
        std::size_t rowBytes = 0;
        gpu::Device::Region region{};
    };

    [[nodiscard]] static constexpr std::size_t getArea(gpu::Device::Region region) noexcept {
        return static_cast<std::size_t>(region.width) * static_cast<std::size_t>(region.height);
    }

    // Empties a layer, whose storage stays for the next patches.
    static void clear(TextureResource::StagedLayer& staged) noexcept;

    // Copies the pixels of the region, which both sides hold.
    static void copy(gpu::Device::PixelFormat format, gpu::Device::Region region, const Rows<const std::uint8_t>& from, const Rows<std::uint8_t>& to);

    // The rows of a patch inside the staged pixels of its layer.
    [[nodiscard]] static Rows<std::uint8_t> getRows(gpu::Device::PixelFormat format, std::vector<std::uint8_t>& pixels, gpu::Device::Region region, std::size_t offset) noexcept;

    // Adds a patch with the pixels of the region, which the rows hold, to the staged pixels of a layer.
    static void append(TextureResource::StagedLayer& staged, gpu::Device::PixelFormat format, gpu::Device::Region region, const Rows<const std::uint8_t>& rows);

    // Leaves each pixel of a layer to the newest patch that holds it, so no two patches share one.
    void settle(TextureResource::StagedLayer& staged, gpu::Device::PixelFormat format);

    // Fills `parts` with the pixels of the region that no newer patch took, as few rectangles as its rows allow, and takes them. The region lies in the bounds that `taken` covers.
    void take(gpu::Device::Region region, gpu::Device::Region bounds);

    // Lists the texture for the next upload, once however many of its layers changed.
    void add(const std::shared_ptr<TextureResource>& resource);

    std::vector<std::weak_ptr<TextureResource>> changed;
    std::vector<std::weak_ptr<TextureResource>> uploaded;
    std::vector<std::weak_ptr<TextureResource>> walking;
    std::vector<std::shared_ptr<TextureResource>> sending;
    gpu::RegionSweep sweep;

    // Which pixels of a layer a newer patch took, the parts that a patch keeps, and the parts that reach the row above and the row that a walk stands at.
    std::vector<bool> taken;
    std::vector<gpu::Device::Region> parts;
    std::vector<gpu::Device::Region> above;
    std::vector<gpu::Device::Region> current;

    // The layer that takes the place of one whose patches settled, whose memory returns after an upload without any.
    TextureResource::StagedLayer settling;
    std::uint64_t settledAt = 0;
    std::uint64_t uploads = 0;
};

} // namespace haylen::graphics
