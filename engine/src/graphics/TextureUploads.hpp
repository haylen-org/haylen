#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "haylen/gpu/Device.hpp"

namespace haylen::graphics {

class TextureResource;

// The pixels of dynamic textures that changed since the last upload, which reach the GPU device in one call before the passes of each frame. The lists that an upload walks stay from upload to upload, so none of them allocates once they have grown.
class TextureUploads final {
  public:
    // Keeps the pixels of the region of a layer of a texture that changed for the next upload, out of every pixel of the layer. A layer that already waits for an upload keeps the smallest region that holds both changes, from the newer pixels.
    void stage(const std::shared_ptr<TextureResource>& resource, int layer, std::span<const std::uint8_t> pixels, gpu::Device::Region region);

    // Stages every layer of a texture whose image a new device made empty again, out of the pixels of all of them one after another, with the regions that still waited for an upload on top, whose pixels are newer.
    void restage(const std::shared_ptr<TextureResource>& resource, std::span<std::uint8_t> pixels);

    // Whether every pixel of the texture still waits for an upload.
    [[nodiscard]] static bool isWaitingWhole(const TextureResource& resource) noexcept;

    // Gives a texture what another one waits to upload, whose image it took.
    void move(TextureResource& from, const std::shared_ptr<TextureResource>& to);

    // Drops what a layer of the texture waits to upload, such as when the texture takes a new image.
    static void discard(TextureResource& resource, int layer) noexcept;

    // Adds the regions that changed to the writes of the frame, whose pixels stay until `finish`, and returns their bytes.
    std::size_t gather(std::vector<gpu::Device::ImageWrite>& writes);

    // Generates the mip levels of the textures whose GPU makes them once the device took the writes. A texture that changed for the upload before but not for this one gives its staging memory back.
    void finish(gpu::Device& gpu);

  private:
    // Lists the texture for the next upload, once however many of its layers changed.
    void add(const std::shared_ptr<TextureResource>& resource);

    std::vector<std::weak_ptr<TextureResource>> changed;
    std::vector<std::weak_ptr<TextureResource>> uploaded;
    std::vector<std::weak_ptr<TextureResource>> walking;
    std::vector<std::shared_ptr<TextureResource>> sending;
    std::uint64_t uploads = 0;
};

} // namespace haylen::graphics
