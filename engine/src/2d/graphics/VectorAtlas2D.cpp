#include "2d/graphics/VectorAtlas2D.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <span>
#include <utility>

#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/Device.hpp"

namespace haylen::graphics2d {

VectorAtlas2D::VectorAtlas2D(graphics::Device& graphicsDevice, core::JobSystem& jobSystem) : device(graphicsDevice), jobs(jobSystem) {
    device.follow({.refill = [this] { refill(); }}, lifetime.getLifetime());
}

VectorAtlas2D::~VectorAtlas2D() {
    link->atlas = nullptr;
}

int VectorAtlas2D::stepOf(float scale) noexcept {
    return static_cast<int>(std::ceil(std::log2(scale) * static_cast<float>(kStepsPerOctave) - 0.001F));
}

float VectorAtlas2D::scaleOf(int step) noexcept {
    return std::exp2(static_cast<float>(step) / static_cast<float>(kStepsPerOctave));
}

// A raster never outgrows the largest page, nor the largest texture of the device, with a pixel to spare on each side.
int VectorAtlas2D::clampStep(const graphics::VectorImage& image, int step) const noexcept {
    const math::Vec2 size = image.getSize();
    const float largest = static_cast<float>(std::min(device.getMaxTextureSize(), kMaxPageSize) - 2);
    return std::min(step, static_cast<int>(std::floor(std::log2(largest / std::max(size.x, size.y)) * static_cast<float>(kStepsPerOctave))));
}

VectorAtlas2D::Raster VectorAtlas2D::find(const graphics::VectorImage& image, float scale, std::uint64_t frame) {
    currentFrame = frame;
    const int step = clampStep(image, stepOf(scale));
    const auto known = images.find(image.getId());
    const Entry* entry = nullptr;
    if (known == images.end()) {
        entry = &place(image.getId(), step, image.rasterize(scaleOf(step)), frame);
    } else if (const auto exact = known->second.find(step); exact != known->second.end()) {
        entry = &exact->second;
    } else {
        // Until the raster of the step arrives, the nearest step the atlas holds draws in its place.
        request(image, step);
        const std::map<int, Entry>& steps = known->second;
        const auto above = steps.lower_bound(step);
        const auto below = above == steps.begin() ? above : std::prev(above);
        entry = above == steps.end() || step - below->first <= above->first - step ? &below->second : &above->second;
    }

    Page& page = pages[entry->page];
    page.frame = frame;
    return {page.texture, entry->source};
}

void VectorAtlas2D::request(const graphics::VectorImage& image, int step) {
    if (!pending.emplace(image.getId(), step).second) {
        return;
    }

    jobs.schedule([owner = std::weak_ptr<Link>(link), image, step, queue = &jobs] { rasterize(owner, image, step, *queue); });
}

// Makes the raster on the task pool and hands it to the frame thread.
void VectorAtlas2D::rasterize(const std::weak_ptr<Link>& owner, const graphics::VectorImage& image, int step, core::JobSystem& queue) {
    graphics::Image raster = image.rasterize(scaleOf(step));
    queue.postToFrame([owner, id = image.getId(), step, raster = std::move(raster)] { receive(owner, id, step, raster); });
}

// The image may have left the atlas and come back with this step made at once meanwhile, which keeps its place.
void VectorAtlas2D::receive(const std::weak_ptr<Link>& owner, std::uint32_t id, int step, const graphics::Image& raster) {
    const std::shared_ptr<Link> alive = owner.lock();
    if (alive == nullptr || alive->atlas == nullptr) {
        return;
    }

    VectorAtlas2D& atlas = *alive->atlas;
    atlas.pending.erase({id, step});
    const auto known = atlas.images.find(id);
    if (known == atlas.images.end() || !known->second.contains(step)) {
        atlas.place(id, step, raster, atlas.currentFrame);
    }
}

const VectorAtlas2D::Entry& VectorAtlas2D::place(std::uint32_t image, int step, const graphics::Image& raster, std::uint64_t frame) {
    const int width = raster.getWidth();
    const int height = raster.getHeight();
    const std::size_t index = findRoom(width, height, frame);
    Page& page = pages[index];

    const std::span<const std::uint8_t> source = raster.getPixels();
    const auto rowBytes = static_cast<std::size_t>(width) * 4U;
    for (int row = 0; row < height; ++row) {
        const std::size_t from = static_cast<std::size_t>(row) * rowBytes;
        const std::size_t to = (static_cast<std::size_t>(page.cursorY + row) * static_cast<std::size_t>(page.width) + static_cast<std::size_t>(page.cursorX)) * 4U;
        std::copy_n(source.begin() + static_cast<std::ptrdiff_t>(from), rowBytes, page.pixels.begin() + static_cast<std::ptrdiff_t>(to));
    }

    const Entry entry{.page = index, .source = {static_cast<float>(page.cursorX), static_cast<float>(page.cursorY), static_cast<float>(width), static_cast<float>(height)}};
    const graphics::Device::Region placed{page.cursorX, page.cursorY, width, height};
    page.changed = page.changed ? page.changed->merged(placed) : placed;
    page.cursorX += width + 1;
    page.rowHeight = std::max(page.rowHeight, height);
    page.rasters.emplace_back(image, step);
    return images[image].insert_or_assign(step, entry).first->second;
}

// A raster goes on the current shelf of the first page with room, or starts a new shelf there. Otherwise a new page starts, or, once the atlas holds as many pages as it may, the page that drew longest ago starts over.
std::size_t VectorAtlas2D::findRoom(int width, int height, std::uint64_t frame) {
    for (std::size_t index = 0; index < pages.size(); ++index) {
        Page& page = pages[index];
        if (page.cursorX + width + 1 <= page.width && page.cursorY + height + 1 <= page.height) {
            return index;
        }

        if (width + 2 <= page.width && page.cursorY + page.rowHeight + height + 2 <= page.height) {
            page.cursorX = 1;
            page.cursorY += page.rowHeight + 1;
            page.rowHeight = 0;
            return index;
        }
    }

    auto index = static_cast<std::size_t>(std::ranges::find(pages, 0, &Page::width) - pages.begin());
    if (index == pages.size() && pages.size() >= kMaxPages) {
        const auto oldest = std::min_element(pages.begin(), pages.end(), [](const Page& lhs, const Page& rhs) { return lhs.frame < rhs.frame; });
        if (oldest->frame != frame) {
            index = static_cast<std::size_t>(oldest - pages.begin());
        }
    }

    if (index == pages.size()) {
        pages.emplace_back();
    }

    const bool large = width + 2 > kPageSize || height + 2 > kPageSize;
    startPage(index, large ? width + 2 : kPageSize, large ? height + 2 : kPageSize);
    return index;
}

// A page that starts over takes a new texture, so the draws of the frame keep the image their rasters were placed on.
void VectorAtlas2D::startPage(std::size_t index, int width, int height) {
    clearPage(index);
    Page& page = pages[index];
    page.pixels.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4U, 0);
    page.width = width;
    page.height = height;
    page.texture = device.createDynamicTexture(graphics::Image(width, height, page.pixels), {.filter = graphics::Texture::Filter::Linear, .announcesLoss = false});
}

void VectorAtlas2D::clearPage(std::size_t index) {
    Page& page = pages[index];
    for (const auto& [image, step] : page.rasters) {
        const auto found = images.find(image);
        if (found == images.end()) {
            continue;
        }

        if (const auto entry = found->second.find(step); entry != found->second.end() && entry->second.page == index) {
            found->second.erase(entry);
        }

        if (found->second.empty()) {
            images.erase(found);
        }
    }

    page = Page{};
}

void VectorAtlas2D::refill() {
    for (Page& page : pages) {
        if (page.width > 0) {
            page.changed = graphics::Device::Region{0, 0, page.width, page.height};
        }
    }

    stage();
}

// Each page sends only the region of the rasters that it took since the last upload.
void VectorAtlas2D::stage() {
    for (std::size_t index = 0; index < pages.size(); ++index) {
        Page& page = pages[index];
        const bool large = page.width > kPageSize || page.height > kPageSize;
        if (large && page.frame + kIdleFrames < currentFrame) {
            clearPage(index);
        } else if (page.changed) {
            device.updateTexture(page.texture, page.pixels, *page.changed);
            page.changed.reset();
        }
    }
}

} // namespace haylen::graphics2d
