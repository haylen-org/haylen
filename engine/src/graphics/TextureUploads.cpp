#include "graphics/TextureUploads.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <numeric>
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
    add(resource);

    const gpu::Device::PixelFormat format = resource->format;
    staged.region = region;
    staged.patches.assign(1, {.region = region, .offset = 0});
    staged.pixels.resize(gpu::ImageInfo::getRegionBytes(format, region.width, region.height));
    const Rows<const std::uint8_t> whole{pixels, gpu::ImageInfo::getRowBytes(format, resource->width), {0, 0, resource->width, resource->height}};
    copy(format, region, whole, getRows(format, staged.pixels, region, 0));
}

void TextureUploads::stageRegion(const std::shared_ptr<TextureResource>& resource, int layer, std::span<const std::uint8_t> pixels, std::size_t rowBytes, gpu::Device::Region region) {
    TextureResource::StagedLayer& staged = resource->staged[static_cast<std::size_t>(layer)];
    if (!staged.pending) {
        staged.region = region;
        staged.patches.clear();
        staged.pixels.clear();
    }

    staged.pending = true;
    staged.region = region.merged(staged.region);
    add(resource);

    const gpu::Device::PixelFormat format = resource->format;
    const Rows<const std::uint8_t> rows{pixels, rowBytes, region};
    parts.assign(1, region);
    for (const TextureResource::StagedPatch& patch : staged.patches) {
        const gpu::Device::Region shared = patch.region.intersected(region);
        if (!shared.isEmpty()) {
            copy(format, shared, rows, getRows(format, staged.pixels, patch.region, patch.offset));
            cut(shared);
        }
    }

    for (const gpu::Device::Region part : parts) {
        const std::size_t offset = staged.pixels.size();
        staged.pixels.resize(offset + gpu::ImageInfo::getRegionBytes(format, part.width, part.height));
        staged.patches.push_back({.region = part, .offset = offset});
        copy(format, part, rows, getRows(format, staged.pixels, part, offset));
    }
}

void TextureUploads::copy(gpu::Device::PixelFormat format, gpu::Device::Region region, const Rows<const std::uint8_t>& from, const Rows<std::uint8_t>& to) {
    const std::size_t pixelBytes = gpu::ImageInfo::getRowBytes(format, 1);
    const std::size_t count = gpu::ImageInfo::getRowBytes(format, region.width);
    // clang-format off
    const auto locate = [&](const auto& rows, int row) {
        const auto line = static_cast<std::size_t>(region.y + row - rows.region.y);
        const auto column = static_cast<std::size_t>(region.x - rows.region.x);
        return line * rows.rowBytes + column * pixelBytes;
    };
    // clang-format on
    for (int row = 0; row < region.height; ++row) {
        const std::span<const std::uint8_t> source = from.bytes.subspan(locate(from, row), count);
        std::ranges::copy(source, to.bytes.subspan(locate(to, row), count).begin());
    }
}

TextureUploads::Rows<std::uint8_t> TextureUploads::getRows(gpu::Device::PixelFormat format, std::vector<std::uint8_t>& pixels, gpu::Device::Region region, std::size_t offset) noexcept {
    return {std::span(pixels).subspan(offset), gpu::ImageInfo::getRowBytes(format, region.width), region};
}

void TextureUploads::cut(gpu::Device::Region region) {
    leftParts.clear();
    for (const gpu::Device::Region part : parts) {
        const gpu::Device::Region shared = part.intersected(region);
        if (shared.isEmpty()) {
            leftParts.push_back(part);
            continue;
        }

        const int sharedRight = shared.x + shared.width;
        const int sharedBottom = shared.y + shared.height;
        const std::array<gpu::Device::Region, 4> around{{
            {part.x, part.y, part.width, shared.y - part.y},
            {part.x, sharedBottom, part.width, part.y + part.height - sharedBottom},
            {part.x, shared.y, shared.x - part.x, shared.height},
            {sharedRight, shared.y, part.x + part.width - sharedRight, shared.height},
        }};
        std::ranges::copy_if(around, std::back_inserter(leftParts), [](gpu::Device::Region left) { return !left.isEmpty(); });
    }

    std::swap(parts, leftParts);
}

void TextureUploads::add(const std::shared_ptr<TextureResource>& resource) {
    if (!resource->pending) {
        resource->pending = true;
        changed.push_back(resource);
    }
}

void TextureUploads::restage(const std::shared_ptr<TextureResource>& resource, std::span<std::uint8_t> pixels) {
    const std::size_t layerBytes = pixels.size() / resource->staged.size();
    const gpu::Device::Region image{0, 0, resource->width, resource->height};
    const std::size_t imageRow = gpu::ImageInfo::getRowBytes(resource->format, resource->width);
    for (std::size_t layer = 0; layer < resource->staged.size(); ++layer) {
        const std::span<std::uint8_t> whole = pixels.subspan(layer * layerBytes, layerBytes);
        TextureResource::StagedLayer& staged = resource->staged[layer];
        for (std::size_t patch = 0; staged.pending && patch < staged.patches.size(); ++patch) {
            const TextureResource::StagedPatch& changes = staged.patches[patch];
            const Rows<std::uint8_t> rows = getRows(resource->format, staged.pixels, changes.region, changes.offset);
            copy(resource->format, changes.region, {rows.bytes, rows.rowBytes, rows.region}, {whole, imageRow, image});
        }

        stage(resource, static_cast<int>(layer), whole, image);
    }
}

bool TextureUploads::isWaitingWhole(const TextureResource& resource) noexcept {
    const gpu::Device::Region whole{0, 0, resource.width, resource.height};
    const std::size_t pixels = static_cast<std::size_t>(resource.width) * static_cast<std::size_t>(resource.height);
    // clang-format off
    const auto waitsWhole = [&](const TextureResource::StagedLayer& staged) {
        const auto add = [](std::size_t sum, const TextureResource::StagedPatch& patch) { return sum + static_cast<std::size_t>(patch.region.width) * static_cast<std::size_t>(patch.region.height); };
        return staged.pending && staged.region == whole && std::accumulate(staged.patches.begin(), staged.patches.end(), std::size_t{0}, add) == pixels;
    };
    // clang-format on
    return !resource.staged.empty() && std::ranges::all_of(resource.staged, waitsWhole);
}

void TextureUploads::move(TextureResource& from, const std::shared_ptr<TextureResource>& to) {
    to->staged = std::exchange(from.staged, {});
    if (std::ranges::any_of(to->staged, &TextureResource::StagedLayer::pending)) {
        add(to);
    }
}

void TextureUploads::discard(TextureResource& resource, int layer) noexcept {
    resource.staged[static_cast<std::size_t>(layer)].pending = false;
}

std::size_t TextureUploads::gather(std::vector<gpu::Device::ImageWrite>& writes) {
    ++uploads;
    std::swap(changed, walking);
    sending.clear();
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

            for (const TextureResource::StagedPatch& patch : staged.patches) {
                const std::size_t size = gpu::ImageInfo::getRegionBytes(resource->format, patch.region.width, patch.region.height);
                writes.push_back({.image = resource->image.get(), .layer = static_cast<int>(layer), .region = patch.region, .pixels = std::as_bytes(std::span(staged.pixels)).subspan(patch.offset, size)});
            }

            bytes += staged.pixels.size();
            staged.pending = false;
        }

        resource->pending = false;
        resource->uploadedAt = uploads;
        sending.push_back(std::move(resource));
    }

    return bytes;
}

void TextureUploads::finish(gpu::Device& gpu) {
    for (const std::shared_ptr<TextureResource>& resource : sending) {
        if (resource->generatesMipmaps) {
            gpu.generateMipmaps(resource->image.get());
        }
    }

    sending.clear();
    for (const std::weak_ptr<TextureResource>& sent : uploaded) {
        const std::shared_ptr<TextureResource> resource = sent.lock();
        if (resource && !resource->pending && resource->uploadedAt != uploads) {
            for (TextureResource::StagedLayer& staged : resource->staged) {
                staged.pixels = std::vector<std::uint8_t>();
                staged.patches = std::vector<TextureResource::StagedPatch>();
            }
        }
    }

    std::swap(uploaded, walking);
    walking.clear();
}

} // namespace haylen::graphics
