#include "haylen/3d/graphics/CopyBlocks3D.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include "haylen/3d/graphics/RenderWorld3D.hpp"

namespace haylen::graphics3d {

// Copies that scatter in every placement gain little from a sort, so each sort doubles the wait for the next one, and copies that stay compact for the longest wait start again from the shortest.
void CopyBlocks3D::place(const Copies3D& copies, const math::Sphere3D& mesh) {
    // How far the radii of the blocks may grow before their copies take a new order.
    constexpr float kSpread = 2.0F;
    ++age;
    const bool keeps = keepsOrder(copies);
    waiting = !keeps || measure(copies, mesh) > compactness * kSpread;
    if (!waiting) {
        patience = age >= kMaxPatience ? 1U : patience;
        return;
    }

    if (order.empty() || age >= patience) {
        sort(copies, mesh);
        compactness = measure(copies, mesh);
        patience = std::min(patience * 2, kMaxPatience);
        age = 0;
        waiting = false;
        return;
    }

    if (!keeps) {
        refill(copies);
        waiting = measure(copies, mesh) > compactness * kSpread;
    }
}

void CopyBlocks3D::clear() noexcept {
    blocks.clear();
    order.clear();
    straight = 0;
    compactness = 0.0F;
    age = 0;
    patience = 1;
    waiting = false;
}

void CopyBlocks3D::keepLevels(std::span<const std::uint8_t> shown) noexcept {
    for (std::size_t index = 0; index < std::min(blocks.size(), shown.size()); ++index) {
        blocks[index].level = shown[index];
    }
}

// The order holds while the same copies show and each still mirrors the mesh or not as before.
bool CopyBlocks3D::keepsOrder(const Copies3D& copies) const noexcept {
    std::size_t shown = 0;
    for (std::size_t copy = 0; copy < copies.transforms.size(); ++copy) {
        shown += copies.isVisible(copy) ? 1U : 0U;
    }

    if (shown != order.size()) {
        return false;
    }

    for (std::size_t index = 0; index < order.size(); ++index) {
        const std::uint32_t copy = order[index];
        if (!shows(copies, copy, index >= straight)) {
            return false;
        }
    }

    return true;
}

// The copies follow the curve that keeps neighbors in space next to each other, and copies at one point keep the order of the app.
void CopyBlocks3D::sort(const Copies3D& copies, const math::Sphere3D& mesh) {
    constexpr float kFar = std::numeric_limits<float>::max();
    math::Box3D box{.min = {kFar, kFar, kFar}, .max = {-kFar, -kFar, -kFar}};
    for (std::size_t copy = 0; copy < copies.transforms.size(); ++copy) {
        if (copies.isVisible(copy)) {
            box = box.merged(copies.transforms[copy].apply(mesh.center));
        }
    }

    std::vector<std::pair<std::uint32_t, std::uint32_t>> codes;
    codes.reserve(copies.transforms.size());
    straight = 0;
    for (std::size_t copy = 0; copy < copies.transforms.size(); ++copy) {
        if (copies.isVisible(copy)) {
            const bool mirrored = isMirrored(copies.transforms[copy]);
            straight += mirrored ? 0U : 1U;
            codes.emplace_back(makeCode(copies.transforms[copy].apply(mesh.center), box) | (mirrored ? 1U << 31U : 0U), static_cast<std::uint32_t>(copy));
        }
    }

    std::ranges::sort(codes);
    noteLevels(copies.transforms.size());
    order.clear();
    for (const auto& [code, copy] : codes) {
        order.push_back(copy);
    }

    divide();
}

// The copies that still show keep their order, and those that came follow them.
void CopyBlocks3D::refill(const Copies3D& copies) {
    noteLevels(copies.transforms.size());
    previous.swap(order);
    order.clear();
    for (const bool mirrored : {false, true}) {
        for (const std::uint32_t copy : previous) {
            if (shows(copies, copy, mirrored)) {
                order.push_back(copy);
            }
        }

        for (std::uint32_t copy = 0; copy < levels.size(); ++copy) {
            if (levels[copy] == kUnplaced && shows(copies, copy, mirrored)) {
                order.push_back(copy);
            }
        }

        straight = mirrored ? straight : static_cast<std::uint32_t>(order.size());
    }

    divide();
}

void CopyBlocks3D::noteLevels(std::size_t count) {
    levels.assign(count, kUnplaced);
    for (const Block& block : blocks) {
        for (const std::uint32_t copy : std::span<const std::uint32_t>(order).subspan(block.first, block.count)) {
            if (copy < count) {
                levels[copy] = block.level;
            }
        }
    }
}

// Cuts the order into blocks, each of which starts at the level that its first copy drew at.
void CopyBlocks3D::divide() {
    std::size_t size = kMinCopies;
    while (order.size() > size * kMaxBlocks) {
        size *= 2;
    }

    blocks.clear();
    addBlocks(0, straight, static_cast<std::uint32_t>(size));
    addBlocks(straight, static_cast<std::uint32_t>(order.size()), static_cast<std::uint32_t>(size));
    for (Block& block : blocks) {
        const std::uint8_t level = levels[order[block.first]];
        block.level = level != kUnplaced ? level : std::uint8_t{0};
    }

    ++generation;
}

void CopyBlocks3D::addBlocks(std::uint32_t first, std::uint32_t end, std::uint32_t size) {
    for (std::uint32_t start = first; start < end; start += size) {
        blocks.push_back({.first = start, .count = std::min(size, end - start)});
    }
}

// Takes the sphere of every block, around the middle of the box of its copies, and returns the sum of their radii.
float CopyBlocks3D::measure(const Copies3D& copies, const math::Sphere3D& mesh) noexcept {
    float reach = 0.0F;
    for (Block& block : blocks) {
        const std::span<const std::uint32_t> members = std::span<const std::uint32_t>(order).subspan(block.first, block.count);
        const math::Vec3 start = copies.transforms[members.front()].apply(mesh.center);
        math::Box3D box{.min = start, .max = start};
        for (const std::uint32_t copy : members) {
            box = box.merged(copies.transforms[copy].apply(mesh.center));
        }

        block.bounds = {.center = box.getCenter(), .radius = 0.0F};
        block.radius = 0.0F;
        for (const std::uint32_t copy : members) {
            const math::Sphere3D placed = RenderWorld3D::placeBounds(mesh, copies.transforms[copy]);
            block.radius = std::max(block.radius, placed.radius);
            block.bounds.radius = std::max(block.bounds.radius, math::Vec3::distance(placed.center, block.bounds.center) + placed.radius);
        }

        reach += block.bounds.radius;
    }

    return reach;
}

bool CopyBlocks3D::shows(const Copies3D& copies, std::uint32_t copy, bool mirrored) noexcept {
    return copy < copies.transforms.size() && copies.isVisible(copy) && isMirrored(copies.transforms[copy]) == mirrored;
}

bool CopyBlocks3D::isMirrored(const math::Mat4& copy) noexcept {
    return copy.getLinear().getDeterminant() < 0.0F;
}

// The place of a point along the curve, from ten bits of each axis measured by the longest side of the box, so its cells are cubes.
std::uint32_t CopyBlocks3D::makeCode(math::Vec3 point, const math::Box3D& box) noexcept {
    constexpr float kCells = 1023.0F;
    const math::Vec3 size = box.getSize();
    const float side = std::max({size.x, size.y, size.z});
    if (side <= 0.0F || !std::isfinite(side)) {
        return 0;
    }

    const math::Vec3 cell = (point - box.min) / side * kCells;
    return spreadBits(static_cast<std::uint32_t>(cell.x)) << 2U | spreadBits(static_cast<std::uint32_t>(cell.y)) << 1U | spreadBits(static_cast<std::uint32_t>(cell.z));
}

// Leaves two zeros after each of the ten bits of the value.
std::uint32_t CopyBlocks3D::spreadBits(std::uint32_t value) noexcept {
    value = (value | value << 16U) & 0x030000FFU;
    value = (value | value << 8U) & 0x0300F00FU;
    value = (value | value << 4U) & 0x030C30C3U;
    return (value | value << 2U) & 0x09249249U;
}

} // namespace haylen::graphics3d
