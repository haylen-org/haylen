#include "3d/graphics/LightClusters3D.hpp"

#include <algorithm>
#include <cmath>

#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// Each light reaches a box of clusters, which it joins in two passes: the first counts the lights of each cluster, which places the list of each cluster after the one before it, and the second writes the lights into those places.
void LightClusters3D::build(const Frame& frame, std::span<const Light> lights) {
    const bool found = find(frame, lights);
    if (!found && listed) {
        return;
    }

    changed = true;
    listed = true;
    counts.fill(0);
    for (std::size_t index = 0; index < lights.size(); ++index) {
        addToCells(reaches[index], lights[index].index, false);
    }

    std::uint32_t listedTotal = 0;
    for (std::size_t cell = 0; cell < offsets.size(); ++cell) {
        offsets[cell] = listedTotal;
        listedTotal += counts[cell];
    }

    halves.assign(static_cast<std::size_t>(rows) * kWidth * 2, 0);
    counts.fill(0);
    for (std::size_t index = 0; index < lights.size(); ++index) {
        addToCells(reaches[index], lights[index].index, true);
    }

    // Each cluster takes two words of the table, the first of its lights in the list and their count, each as its lower and upper halves.
    for (std::size_t cell = 0; cell < offsets.size(); ++cell) {
        halves[cell * 4] = static_cast<std::uint16_t>(offsets[cell] & 0xFFFFU);
        halves[cell * 4 + 1] = static_cast<std::uint16_t>(offsets[cell] >> 16U);
        halves[cell * 4 + 2] = static_cast<std::uint16_t>(counts[cell] & 0xFFFFU);
        halves[cell * 4 + 3] = static_cast<std::uint16_t>(counts[cell] >> 16U);
    }
}

void LightClusters3D::plan(const Frame& frame, std::span<const Light> lights) {
    if (find(frame, lights)) {
        listed = false;
    }
}

// The grid and the box of each light follow the frame and the lights, and the sum of the clusters of the boxes sizes the list before any light joins it. This returns whether the lists changed since the last build or plan, which those of a view that no light reaches do not, however its camera moves.
bool LightClusters3D::find(const Frame& frame, std::span<const Light> lights) {
    changed = false;
    if (hasBuilt && frame == current && std::ranges::equal(lights, built)) {
        return false;
    }

    const bool wasEmpty = hasBuilt && total == 0;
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
    boxes.clear();
    total = 0;
    for (const Light& light : lights) {
        const Reach found = reach(light);
        reaches.push_back(found);
        if (found.slices.last < found.slices.first) {
            continue;
        }

        const auto columns = static_cast<std::uint32_t>(found.columns.last - found.columns.first + 1);
        const auto rowCount = static_cast<std::uint32_t>(found.rows.last - found.rows.first + 1);
        const auto slices = static_cast<std::uint32_t>(found.slices.last - found.slices.first + 1);
        total += columns * rowCount * slices;

        const std::uint32_t across = static_cast<std::uint32_t>(found.columns.first) | static_cast<std::uint32_t>(found.columns.last) << 8U | static_cast<std::uint32_t>(found.rows.first) << 16U | static_cast<std::uint32_t>(found.rows.last) << 24U;
        const std::uint32_t deep = static_cast<std::uint32_t>(found.slices.first) | static_cast<std::uint32_t>(found.slices.last) << 8U | static_cast<std::uint32_t>(light.index) << 16U;
        boxes.push_back(across);
        boxes.push_back(deep);
    }

    const std::size_t words = kTableWords + (total + 1) / 2;
    rows = static_cast<int>((words + kWidth - 1) / kWidth);
    changed = !wasEmpty || total > 0;
    return changed;
}

bool LightClusters3D::isChanged() const noexcept {
    return changed;
}

std::array<float, 4> LightClusters3D::getTiles() const noexcept {
    return {static_cast<float>(tileWidth), static_cast<float>(tileHeight), 0.0F, 0.0F};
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

std::span<const std::uint16_t> LightClusters3D::getLights(int cell) const noexcept {
    const auto place = static_cast<std::size_t>(cell);
    return std::span(halves).subspan(kTableWords * 2 + offsets[place], counts[place]);
}

std::span<const std::uint32_t> LightClusters3D::getBoxes() const noexcept {
    return boxes;
}

int LightClusters3D::getListWords() const noexcept {
    return static_cast<int>((total + 1) / 2);
}

std::span<const std::byte> LightClusters3D::getWords() const noexcept {
    return std::as_bytes(std::span(halves));
}

std::span<const std::uint16_t> LightClusters3D::getHalves() const noexcept {
    return halves;
}

int LightClusters3D::getRows() const noexcept {
    return rows;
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

void LightClusters3D::addToCells(const Reach& range, std::uint16_t index, bool filling) noexcept {
    for (int slice = range.slices.first; slice <= range.slices.last; ++slice) {
        for (int row = range.rows.first; row <= range.rows.last; ++row) {
            for (int column = range.columns.first; column <= range.columns.last; ++column) {
                const auto cell = static_cast<std::size_t>((slice * kRows + row) * kColumns + column);
                if (filling) {
                    halves[kTableWords * 2 + offsets[cell] + counts[cell]] = index;
                }

                ++counts[cell];
            }
        }
    }
}

} // namespace haylen::graphics3d
