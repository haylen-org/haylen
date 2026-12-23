#include "3d/graphics/ShadowCache3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>

namespace haylen::graphics3d {

ShadowCache3D::ShadowCache3D(const ShadowPlanner3D& shadows) : planner(shadows), atlas(makeAtlas(shadows)) {}

ShadowAtlas3D ShadowCache3D::makeAtlas(const ShadowPlanner3D& shadows) {
    const math::Rect2D region = shadows.getLocalRegion();
    return {static_cast<int>(region.x), static_cast<int>(region.y), static_cast<int>(region.width), shadows.getMinTileSize()};
}

void ShadowCache3D::begin(const Quality3D::Shadows& value) {
    if (atlas.getSide() != static_cast<int>(planner.getLocalRegion().width)) {
        atlas = makeAtlas(planner);
        for (Entry& entry : entries) {
            entry.pixels.reset();
            entry.size = 0;
            entry.drawn = false;
        }
    }

    quality = value;
    asked = 0;
    for (Entry& entry : entries) {
        entry.requested = false;
    }
}

std::optional<std::size_t> ShadowCache3D::request(const Key& key, const lighting3d::Light3D& light, std::size_t buffer, float texels, float share) {
    const auto found = std::ranges::find(entries, key, &Entry::key);
    if (found != entries.end() && found->requested) {
        found->texels = std::max(found->texels, texels);
        found->share = std::max(found->share, share);
        return static_cast<std::size_t>(found - entries.begin());
    }

    // The entries of the frame before that no view asked for leave in `place`, so only the entries asked for count.
    if (asked == getCapacity()) {
        return std::nullopt;
    }

    ++asked;
    Entry& entry = found != entries.end() ? *found : entries.emplace_back();
    entry.key = key;
    entry.light = light;
    entry.buffer = buffer;
    entry.texels = texels;
    entry.share = share;
    entry.requested = true;
    return static_cast<std::size_t>(&entry - entries.data());
}

// The entries that no view asked for leave, and the others close up in their order, which `getPlaced` follows. A tile whose side changes leaves its place, and the tiles without a place take one from the largest down. A region where they do not all find a place starts over empty, where tiles of powers of 2 from the largest down always fill it without a gap.
void ShadowCache3D::place() {
    moves.resize(entries.size());
    std::size_t kept = 0;
    for (std::size_t index = 0; index < entries.size(); ++index) {
        if (!entries[index].requested) {
            release(entries[index]);
            continue;
        }

        moves[index] = kept;
        if (kept != index) {
            entries[kept] = std::move(entries[index]);
        }

        ++kept;
    }

    entries.resize(kept);

    for (Entry& entry : entries) {
        entry.wantedSize = chooseSize(entry);
        entry.nextSize = entry.wantedSize;
    }

    fitRegion();
    reduced = static_cast<std::size_t>(std::ranges::count_if(entries, [](const Entry& entry) { return entry.nextSize < entry.wantedSize; }));
    for (Entry& entry : entries) {
        if (entry.nextSize != entry.size) {
            release(entry);
            entry.size = entry.nextSize;
        }

        entry.sizedShare = entry.share;
    }

    order.resize(entries.size());
    for (std::uint32_t index = 0; index < order.size(); ++index) {
        order[index] = index;
    }

    // clang-format off
    std::ranges::sort(order, [this](std::uint32_t lhs, std::uint32_t rhs) {
        return entries[lhs].size != entries[rhs].size ? entries[lhs].size > entries[rhs].size : lhs < rhs;
    });
    // clang-format on

    bool fitted = true;
    for (const std::uint32_t index : order) {
        fitted = fitted && (entries[index].pixels.has_value() || allocate(entries[index]));
    }

    if (fitted) {
        return;
    }

    atlas.clear();
    for (Entry& entry : entries) {
        entry.pixels.reset();
        entry.drawn = false;
    }

    for (const std::uint32_t index : order) {
        static_cast<void>(allocate(entries[index]));
    }
}

std::size_t ShadowCache3D::getCapacity() const noexcept {
    const auto across = static_cast<std::size_t>(atlas.getSide() / atlas.getMinSize());
    return across * across;
}

// The side holds the texels a view wants, as a power of 2 between the smallest side and the largest of a spot light or a face of a point light, and a tile keeps its side while what the views want stays near it. Another part of the texels scales the side with it, so a lower quality halves every tile that has texels to give, and one of the smallest side, which may have given less than its part, takes its side afresh once it comes back.
int ShadowCache3D::chooseSize(const Entry& entry) const noexcept {
    const int smallest = planner.getMinTileSize();
    const int whole = planner.getMaxTileSize(entry.light, quality);
    const int largest = std::max(static_cast<int>(static_cast<float>(whole) * entry.share), smallest);
    const float wanted = std::clamp(std::min(entry.texels, static_cast<float>(whole)) * entry.share, static_cast<float>(smallest), static_cast<float>(largest));
    const float current = static_cast<float>(entry.size) * entry.share / entry.sizedShare;
    const bool known = entry.size > smallest || (entry.size != 0 && entry.share <= entry.sizedShare);
    if (known && wanted <= current * (1.0F + kHysteresis) && wanted >= current * 0.5F * (1.0F - kHysteresis)) {
        return std::clamp(static_cast<int>(current), smallest, largest);
    }

    return std::min(static_cast<int>(std::bit_ceil(static_cast<unsigned>(std::ceil(wanted)))), largest);
}

// While the tiles cover more than the region, the largest of them halves, so the tiles that the views see largest give up texels first.
void ShadowCache3D::fitRegion() {
    const auto side = static_cast<std::int64_t>(atlas.getSide());
    std::int64_t area = 0;
    for (const Entry& entry : entries) {
        area += static_cast<std::int64_t>(entry.nextSize) * entry.nextSize;
    }

    while (area > side * side) {
        Entry* largest = nullptr;
        for (Entry& entry : entries) {
            if (entry.nextSize > atlas.getMinSize() && (largest == nullptr || entry.nextSize > largest->nextSize)) {
                largest = &entry;
            }
        }

        if (largest == nullptr) {
            return;
        }

        const std::int64_t before = static_cast<std::int64_t>(largest->nextSize) * largest->nextSize;
        largest->nextSize /= 2;
        area -= before - before / 4;
    }
}

void ShadowCache3D::release(Entry& entry) {
    if (entry.pixels) {
        atlas.release(*entry.pixels);
        entry.pixels.reset();
    }

    entry.drawn = false;
}

bool ShadowCache3D::allocate(Entry& entry) {
    entry.pixels = atlas.allocate(entry.size);
    entry.drawn = false;
    return entry.pixels.has_value();
}

void ShadowCache3D::prepare(std::size_t entry) {
    Entry& prepared = entries[entry];
    prepared.digest = planner.prepareLocal(prepared.tile, prepared.slot, *prepared.key.world, prepared.light, quality, prepared.key.face, *prepared.pixels);
}

void ShadowCache3D::markDrawn(std::size_t entry) noexcept {
    entries[entry].drawn = true;
    entries[entry].drawnDigest = entries[entry].digest;
}

void ShadowCache3D::forgetDrawn() noexcept {
    for (Entry& entry : entries) {
        entry.drawn = false;
    }
}

} // namespace haylen::graphics3d
