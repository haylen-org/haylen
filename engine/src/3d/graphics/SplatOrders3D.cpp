#include "3d/graphics/SplatOrders3D.hpp"

#include <algorithm>
#include <array>
#include <span>
#include <stdexcept>
#include <utility>

#include "haylen/graphics/Device.hpp"

namespace haylen::graphics3d {

void SplatOrders3D::order(const Sorts& sorts, std::uint64_t instance, const Splats3D& cloud, const SplatKeys3D::Sight& sight) {
    Entry& entry = take(sorts, instance, cloud);
    entry.used = true;
    entry.waits = false;
    if (entry.sight == sight) {
        return;
    }

    entry.waits = entry.sorted && !sorts.sorter->isReady(sorts.composer);
    if (entry.waits) {
        return;
    }

    entry.sight = sight;
    const SplatKeys3D keys(sight, cloud.getBounds());
    if (entry.sorted) {
        sorts.sorter->sort(sorts.composer, cloud, *entry.sorted, keys, entry.image);
        entry.seen = cloud.size();
        return;
    }

    // The places that the order before filled and this one leaves empty reach the GPU too, so no splat of the order before draws there.
    const std::size_t before = entry.seen;
    entry.seen = sorts.order.sort(sorts.jobs, cloud.getCenters(), keys, entry.places);
    const std::size_t changed = std::max({before, entry.seen, std::size_t{1}});
    const int rows = static_cast<int>((changed + Splats3D::kImageSize - 1) / Splats3D::kImageSize);
    const std::span<const std::uint8_t> pixels(reinterpret_cast<const std::uint8_t*>(entry.places.data()), entry.places.size() * sizeof(float));
    sorts.device.updateTexture(entry.image, pixels, {.x = 0, .y = 0, .width = Splats3D::kImageSize, .height = rows});
}

const SplatOrders3D::Entry& SplatOrders3D::get(std::uint64_t instance) const {
    const auto found = std::ranges::find(entries, instance, &Entry::instance);
    if (found == entries.end()) {
        throw std::logic_error("No order of splats of this frame draws the instance.");
    }

    return *found;
}

void SplatOrders3D::endFrame() {
    std::erase_if(entries, [](const Entry& entry) { return !entry.used; });
    for (Entry& entry : entries) {
        entry.used = false;
    }
}

// An instance that draws another cloud than in the frame before starts a new order.
SplatOrders3D::Entry& SplatOrders3D::take(const Sorts& sorts, std::uint64_t instance, const Splats3D& cloud) {
    const auto found = std::ranges::find(entries, instance, &Entry::instance);
    if (found != entries.end() && found->cloud == cloud) {
        return *found;
    }

    Entry& entry = found != entries.end() ? *found : entries.emplace_back();
    entry = {.instance = instance, .cloud = cloud};
    if (sorts.sorter != nullptr && cloud.getCenters().empty()) {
        entry.sorted = sorts.sorter->makeOrder(cloud.size());
        entry.image = sorts.sorter->makeImage(cloud.size());
        return entry;
    }

    const int rows = static_cast<int>((cloud.size() + Splats3D::kImageSize - 1) / Splats3D::kImageSize);
    entry.places.assign(static_cast<std::size_t>(rows) * Splats3D::kImageSize, -1.0F);
    const std::array<std::span<const std::byte>, 1> levels{std::as_bytes(std::span(entry.places))};
    entry.image = sorts.device.createDynamicTexture({.width = Splats3D::kImageSize, .height = rows, .format = gpu::Device::PixelFormat::R32Float, .levels = levels}, {.filter = graphics::Texture::Filter::Nearest, .mipmaps = false, .colorSpace = graphics::Texture::ColorSpace::Linear, .announcesLoss = false});
    return entry;
}

} // namespace haylen::graphics3d
