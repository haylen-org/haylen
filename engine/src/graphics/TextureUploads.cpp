#include "graphics/TextureUploads.hpp"

#include <algorithm>
#include <cstddef>
#include <ranges>
#include <utility>

#include "gpu/ImageInfo.hpp"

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
    staged.area = getArea(region);
    staged.layered = false;
    staged.settled = 1;
    staged.pixels.resize(gpu::ImageInfo::getRegionBytes(format, region.width, region.height));
    const Rows<const std::uint8_t> whole{pixels, gpu::ImageInfo::getRowBytes(format, resource->width), {0, 0, resource->width, resource->height}};
    copy(format, region, whole, getRows(format, staged.pixels, region, 0));
}

void TextureUploads::stageRegion(const std::shared_ptr<TextureResource>& resource, int layer, std::span<const std::uint8_t> pixels, std::size_t rowBytes, gpu::Device::Region region) {
    TextureResource::StagedLayer& staged = resource->staged[static_cast<std::size_t>(layer)];
    const gpu::Device::PixelFormat format = resource->format;
    if (!staged.pending) {
        clear(staged);
        staged.region = region;
        staged.pending = true;
        add(resource);
    }

    // The newer pixels of a region inside the one patch that waits, such as a glyph on a page that is new in the frame, take their place there, so nothing has to settle.
    if (staged.patches.size() == 1 && staged.patches.front().region.merged(region) == staged.patches.front().region) {
        const TextureResource::StagedPatch& patch = staged.patches.front();
        copy(format, region, {pixels, rowBytes, region}, getRows(format, staged.pixels, patch.region, patch.offset));
        return;
    }

    // Regions that change the same pixels again and again in one frame hold no more than twice the memory of the layer.
    const std::size_t mostBytes = 2 * gpu::ImageInfo::getRegionBytes(format, resource->width, resource->height);
    const std::size_t mostPatches = 2 * std::max(staged.settled, kSettledPatches);
    if (staged.pixels.size() >= mostBytes || staged.patches.size() >= mostPatches) {
        settle(staged, format);
        staged.settled = staged.patches.size();
    }

    staged.region = region.merged(staged.region);
    staged.layered = !staged.patches.empty();
    append(staged, format, region, {pixels, rowBytes, region});
}

void TextureUploads::clear(TextureResource::StagedLayer& staged) noexcept {
    staged.patches.clear();
    staged.pixels.clear();
    staged.area = 0;
    staged.layered = false;
    staged.settled = 0;
}

void TextureUploads::append(TextureResource::StagedLayer& staged, gpu::Device::PixelFormat format, gpu::Device::Region region, const Rows<const std::uint8_t>& rows) {
    const std::size_t offset = staged.pixels.size();
    staged.pixels.resize(offset + gpu::ImageInfo::getRegionBytes(format, region.width, region.height));
    staged.patches.push_back({.region = region, .offset = offset});
    staged.area += getArea(region);
    copy(format, region, rows, getRows(format, staged.pixels, region, offset));
}

void TextureUploads::settle(TextureResource::StagedLayer& staged, gpu::Device::PixelFormat format) {
    if (!staged.layered) {
        return;
    }

    staged.layered = false;
    settledAt = uploads;
    sweep.clear();
    for (const TextureResource::StagedPatch& patch : staged.patches) {
        sweep.add(patch.region);
    }

    clear(settling);
    if (!sweep.findOverlap()) {
        // The device sweeps the writes again, which costs less in the order of their rows.
        for (const gpu::RegionSweep::Entry& entry : sweep.getEntries()) {
            settling.patches.push_back(staged.patches[entry.index]);
        }

        std::swap(staged.patches, settling.patches);
        return;
    }

    taken.assign(getArea(staged.region), false);
    for (const TextureResource::StagedPatch& patch : staged.patches | std::views::reverse) {
        take(patch.region, staged.region);
        const Rows<std::uint8_t> rows = getRows(format, staged.pixels, patch.region, patch.offset);
        for (const gpu::Device::Region part : parts) {
            append(settling, format, part, {rows.bytes, rows.rowBytes, rows.region});
        }
    }

    std::swap(staged.patches, settling.patches);
    std::swap(staged.pixels, settling.pixels);
    staged.area = settling.area;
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

void TextureUploads::take(gpu::Device::Region region, gpu::Device::Region bounds) {
    parts.clear();
    above.clear();
    for (int y = region.y; y < region.y + region.height; ++y) {
        const auto line = taken.begin() + static_cast<std::ptrdiff_t>(y - bounds.y) * bounds.width;
        const auto first = line + (region.x - bounds.x);
        const auto last = first + region.width;
        auto waiting = above.begin();
        current.clear();
        for (auto start = std::find(first, last, false); start != last;) {
            const auto stop = std::find(start, last, true);
            gpu::Device::Region run{bounds.x + static_cast<int>(start - line), y, static_cast<int>(stop - start), 1};

            // A run under a part of the same columns makes the part one row longer, and a part without one ends.
            for (; waiting != above.end() && waiting->x < run.x; ++waiting) {
                parts.push_back(*waiting);
            }

            if (waiting != above.end() && waiting->x == run.x && waiting->width == run.width) {
                run = {waiting->x, waiting->y, waiting->width, waiting->height + 1};
                ++waiting;
            }

            current.push_back(run);
            start = std::find(stop, last, false);
        }

        parts.insert(parts.end(), waiting, above.end());
        std::fill(first, last, true);
        std::swap(above, current);
    }

    parts.insert(parts.end(), above.begin(), above.end());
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

bool TextureUploads::isWaitingWhole(TextureResource& resource) {
    const gpu::Device::Region whole{0, 0, resource.width, resource.height};
    const std::size_t pixels = getArea(whole);
    // clang-format off
    const auto waitsWhole = [&](TextureResource::StagedLayer& staged) {
        if (!staged.pending || staged.region != whole || staged.area < pixels) {
            return false;
        }

        settle(staged, resource.format);
        return staged.area == pixels;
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

            settle(staged, resource->format);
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

    if (settledAt + 1 < uploads) {
        settling = {};
    }

    std::swap(uploaded, walking);
    walking.clear();
}

} // namespace haylen::graphics
