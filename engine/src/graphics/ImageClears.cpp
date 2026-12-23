#include "graphics/ImageClears.hpp"

#include <algorithm>
#include <span>
#include <utility>

#include "haylen/graphics/FrameComposer.hpp"

namespace haylen::graphics {

void ImageClears::add(std::shared_ptr<const void> owner, gpu::Device::Image image, std::string_view label) {
    std::erase_if(entries, [](const Entry& entry) { return entry.owner.expired(); });
    entries.push_back({.owner = owner, .owed = std::move(owner), .image = image, .label = label});
}

void ImageClears::restore() {
    for (Entry& entry : entries) {
        entry.owed = entry.owner.lock();
    }
}

bool ImageClears::owes(gpu::Device::Image image) const noexcept {
    return std::ranges::any_of(entries, [image](const Entry& entry) { return entry.owed != nullptr && entry.image.id == image.id; });
}

void ImageClears::draw(FrameComposer& composer) {
    for (Entry& entry : entries) {
        if (!entry.owed) {
            continue;
        }

        const gpu::Device::ColorAttachment color{.image = entry.image, .load = gpu::Device::Load::Clear};
        composer.beginPass({.colors = std::span(&color, 1), .label = entry.label});
        composer.endPass();
        entry.owed.reset();
    }
}

void ImageClears::clear() noexcept {
    entries.clear();
}

} // namespace haylen::graphics
