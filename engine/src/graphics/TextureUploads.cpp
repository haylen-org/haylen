#include "graphics/TextureUploads.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

#include "gpu/ImageInfo.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics {

void TextureUploads::stage(const std::shared_ptr<TextureResource>& resource, int layer, std::span<const std::uint8_t> pixels, gpu::Device::Region region) {
    TextureResource::StagedLayer& staged = resource->staged[static_cast<std::size_t>(layer)];
    if (staged.pending) {
        region = region.merged(staged.region);
    }

    staged.pending = true;
    if (!resource->pending) {
        resource->pending = true;
        changed.push_back(resource);
    }

    const std::size_t pixelBytes = gpu::ImageInfo::getRowBytes(resource->format, 1);
    const std::size_t imageRow = gpu::ImageInfo::getRowBytes(resource->format, resource->width);
    const std::size_t regionRow = gpu::ImageInfo::getRowBytes(resource->format, region.width);
    staged.region = region;
    staged.pixels.resize(regionRow * static_cast<std::size_t>(region.height));
    for (int row = 0; row < region.height; ++row) {
        const std::size_t from = static_cast<std::size_t>(region.y + row) * imageRow + static_cast<std::size_t>(region.x) * pixelBytes;
        std::copy_n(pixels.begin() + static_cast<std::ptrdiff_t>(from), regionRow, staged.pixels.begin() + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(row) * regionRow));
    }
}

void TextureUploads::discard(TextureResource& resource, int layer) noexcept {
    resource.staged[static_cast<std::size_t>(layer)].pending = false;
}

std::size_t TextureUploads::upload(gpu::Device& gpu, std::span<const gpu::Device::ImageWrite> frameImages) {
    ++uploads;
    std::swap(changed, walking);
    sending.clear();
    writes.clear();
    std::size_t bytes = 0;
    for (const std::weak_ptr<TextureResource>& waiting : walking) {
        std::shared_ptr<TextureResource> resource = waiting.lock();
        if (!resource) {
            continue;
        }

        for (std::size_t layer = 0; layer < resource->staged.size(); ++layer) {
            TextureResource::StagedLayer& staged = resource->staged[layer];
            if (!staged.pending) {
                continue;
            }

            writes.push_back({.image = resource->image.get(), .layer = static_cast<int>(layer), .region = staged.region, .pixels = std::as_bytes(std::span(staged.pixels))});
            bytes += staged.pixels.size();
            staged.pending = false;
        }

        resource->pending = false;
        resource->uploadedAt = uploads;
        sending.push_back(std::move(resource));
    }

    writes.insert(writes.end(), frameImages.begin(), frameImages.end());
    if (!writes.empty()) {
        gpu.writeImages(writes);
    }

    for (const std::shared_ptr<TextureResource>& resource : sending) {
        if (resource->generatesMipmaps) {
            gpu.generateMipmaps(resource->image.get());
        }
    }

    writes.clear();
    sending.clear();

    for (const std::weak_ptr<TextureResource>& sent : uploaded) {
        const std::shared_ptr<TextureResource> resource = sent.lock();
        if (resource && !resource->pending && resource->uploadedAt != uploads) {
            for (TextureResource::StagedLayer& staged : resource->staged) {
                staged.pixels = std::vector<std::uint8_t>();
            }
        }
    }

    std::swap(uploaded, walking);
    walking.clear();
    return bytes;
}

} // namespace haylen::graphics
