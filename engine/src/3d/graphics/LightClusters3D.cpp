#include "3d/graphics/LightClusters3D.hpp"

#include <algorithm>
#include <cmath>

#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// Each light reaches a box of clusters, which it joins in two passes: the first counts the lights of each cluster, which places the list of each cluster after the one before it, and the second writes the lights into those places.
void LightClusters3D::build(const Frame& frame, std::span<const Light> lights) {
    changed = !hasBuilt || frame != current || !std::ranges::equal(lights, built);
    if (!changed) {
        return;
    }

    hasBuilt = true;
    current = frame;
    built.assign(lights.begin(), lights.end());
    tileWidth = std::max(1, (frame.width + kColumns - 1) / kColumns);
    tileHeight = std::max(1, (frame.height + kRows - 1) / kRows);

    // The slices grow with the distance up to where the farthest light stops reaching along the camera.
    farDistance = frame.nearPlane * 2.0F;
    for (const Light& light : lights) {
        const float depth = -frame.view.apply(light.position).z;
        farDistance = std::max(farDistance, depth + light.range);
    }

    sliceScale = static_cast<float>(kSlices) / std::log(farDistance / frame.nearPlane);

    reaches.clear();
    counts.fill(0);
    for (const Light& light : lights) {
        reaches.push_back(reach(light));
        addToCells(reaches.back(), light.index, false);
    }

    std::uint32_t total = 0;
    for (std::size_t cell = 0; cell < offsets.size(); ++cell) {
        offsets[cell] = total;
        total += counts[cell];
    }

    listRows = std::max(1, static_cast<int>((total + kListWidth - 1) / kListWidth));
    lists.resize(static_cast<std::size_t>(listRows) * kListWidth);
    counts.fill(0);
    for (std::size_t index = 0; index < lights.size(); ++index) {
        addToCells(reaches[index], lights[index].index, true);
    }

    // The first light of each cluster takes three bytes of its texel, the lowest first, and its count the fourth.
    for (std::size_t cell = 0; cell < offsets.size(); ++cell) {
        const std::uint32_t offset = offsets[cell];
        table[cell * 4] = static_cast<std::byte>(offset & 0xFFU);
        table[cell * 4 + 1] = static_cast<std::byte>((offset >> 8U) & 0xFFU);
        table[cell * 4 + 2] = static_cast<std::byte>((offset >> 16U) & 0xFFU);
        table[cell * 4 + 3] = static_cast<std::byte>(counts[cell]);
    }
}

bool LightClusters3D::isChanged() const noexcept {
    return changed;
}

std::array<float, 4> LightClusters3D::getTiles() const noexcept {
    return {static_cast<float>(tileWidth), static_cast<float>(tileHeight), static_cast<float>(current.height), current.rowsFromBottom ? 1.0F : 0.0F};
}

std::array<float, 4> LightClusters3D::getSlices() const noexcept {
    return {current.nearPlane, sliceScale, farDistance, 0.0F};
}

int LightClusters3D::getCell(float x, float y, float depth) const noexcept {
    if (depth >= farDistance) {
        return -1;
    }

    const int column = std::clamp(static_cast<int>(x) / tileWidth, 0, kColumns - 1);
    const int row = std::clamp(static_cast<int>(y) / tileHeight, 0, kRows - 1);
    return (getSlice(depth) * kRows + row) * kColumns + column;
}

std::span<const std::uint8_t> LightClusters3D::getLights(int cell) const noexcept {
    const auto place = static_cast<std::size_t>(cell);
    return std::span(lists).subspan(offsets[place], counts[place]);
}

std::span<const std::byte> LightClusters3D::getTable() const noexcept {
    return table;
}

std::span<const std::byte> LightClusters3D::getList() const noexcept {
    return std::as_bytes(std::span(lists));
}

int LightClusters3D::getListRows() const noexcept {
    return listRows;
}

// A light reaches the slices between the nearest and the farthest depth of its sphere, and the tiles that the box around its sphere covers on the image, or every tile when its sphere crosses the near plane.
LightClusters3D::Reach LightClusters3D::reach(const Light& light) const noexcept {
    const math::Vec3 center = current.view.apply(light.position);
    const float depth = -center.z;
    if (depth + light.range <= current.nearPlane) {
        return {};
    }

    Reach found{.columns = {0, kColumns - 1}, .rows = {0, kRows - 1}, .slices = {getSlice(depth - light.range), getSlice(depth + light.range)}};
    if (depth - light.range <= current.nearPlane) {
        return found;
    }

    float left = static_cast<float>(current.width);
    float right = 0.0F;
    float top = static_cast<float>(current.height);
    float bottom = 0.0F;
    for (int corner = 0; corner < 8; ++corner) {
        const math::Vec3 offset{(corner & 1) != 0 ? light.range : -light.range, (corner & 2) != 0 ? light.range : -light.range, (corner & 4) != 0 ? light.range : -light.range};
        const math::Vec4 clip = current.projection * math::Vec4::fromVec3(center + offset, 1.0F);
        const float x = (clip.x / clip.w * 0.5F + 0.5F) * static_cast<float>(current.width);
        const float y = (0.5F - clip.y / clip.w * 0.5F) * static_cast<float>(current.height);
        left = std::min(left, x);
        right = std::max(right, x);
        top = std::min(top, y);
        bottom = std::max(bottom, y);
    }

    if (right < 0.0F || bottom < 0.0F || left >= static_cast<float>(current.width) || top >= static_cast<float>(current.height)) {
        return {};
    }

    found.columns = {std::clamp(static_cast<int>(left) / tileWidth, 0, kColumns - 1), std::clamp(static_cast<int>(right) / tileWidth, 0, kColumns - 1)};
    found.rows = {std::clamp(static_cast<int>(top) / tileHeight, 0, kRows - 1), std::clamp(static_cast<int>(bottom) / tileHeight, 0, kRows - 1)};
    return found;
}

int LightClusters3D::getSlice(float depth) const noexcept {
    if (depth <= current.nearPlane) {
        return 0;
    }

    const auto slice = static_cast<int>(std::floor(std::log(depth / current.nearPlane) * sliceScale));
    return std::clamp(slice, 0, kSlices - 1);
}

void LightClusters3D::addToCells(const Reach& range, std::uint8_t index, bool filling) noexcept {
    for (int slice = range.slices.first; slice <= range.slices.last; ++slice) {
        for (int row = range.rows.first; row <= range.rows.last; ++row) {
            for (int column = range.columns.first; column <= range.columns.last; ++column) {
                const auto cell = static_cast<std::size_t>((slice * kRows + row) * kColumns + column);
                if (filling) {
                    lists[offsets[cell] + counts[cell]] = index;
                }

                ++counts[cell];
            }
        }
    }
}

} // namespace haylen::graphics3d
