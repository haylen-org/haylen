#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "haylen/gpu/Device.hpp"

namespace haylen::graphics {

class TextureResource;

// The pixels of dynamic textures that changed since the last upload, which reach the GPU device in one call before the passes of each frame. The lists that an upload walks and the writes it hands the device stay from upload to upload, so none of them allocates once they have grown.
class TextureUploads final {
  public:
    // Keeps the pixels of the region of a layer of a texture that changed for the next upload, out of every pixel of the layer. A layer that already waits for an upload keeps the smallest region that holds both changes, from the newer pixels.
    void stage(const std::shared_ptr<TextureResource>& resource, int layer, std::span<const std::uint8_t> pixels, gpu::Device::Region region);

    // Drops what a layer of the texture waits to upload, such as when the texture takes a new image.
    static void discard(TextureResource& resource, int layer) noexcept;

    // Sends the regions that changed, with the images that the frame fills itself, in one call, generates the mip levels of the textures whose GPU makes them and returns the bytes it sent. A texture that changed for the upload before but not for this one gives its staging memory back.
    std::size_t upload(gpu::Device& gpu, std::span<const gpu::Device::ImageWrite> frameImages);

  private:
    std::vector<std::weak_ptr<TextureResource>> changed;
    std::vector<std::weak_ptr<TextureResource>> uploaded;
    std::vector<std::weak_ptr<TextureResource>> walking;
    std::vector<std::shared_ptr<TextureResource>> sending;
    std::vector<gpu::Device::ImageWrite> writes;
    std::uint64_t uploads = 0;
};

} // namespace haylen::graphics
