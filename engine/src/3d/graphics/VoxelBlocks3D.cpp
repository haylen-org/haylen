#include "3d/graphics/VoxelBlocks3D.hpp"

#include <algorithm>
#include <cmath>

#include "haylen/core/Fnv1a.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

VoxelBlocks3D::VoxelBlocks3D(float smallestVoxel, int resolution) : voxelSize(static_cast<double>(smallestVoxel)), counts{resolution / kSide, resolution / kSide / 2, resolution / kSide} {
    total = static_cast<std::size_t>(counts[0]) * static_cast<std::size_t>(counts[1]) * static_cast<std::size_t>(counts[2]);
    for (Level& level : levels) {
        level.blocks.resize(total);
        level.unknown = total;
    }

    pending = total * kLevels;
    unvisited = pending;
}

int VoxelBlocks3D::wrap(std::int64_t block, std::size_t axis) const noexcept {
    const std::int64_t count = counts[axis];
    return static_cast<int>(((block % count) + count) % count);
}

VoxelBlocks3D::Block& VoxelBlocks3D::at(Level& level, const std::array<std::int64_t, 3>& block) const noexcept {
    const int place = (wrap(block[2], 2) * counts[1] + wrap(block[1], 1)) * counts[0] + wrap(block[0], 0);
    return level.blocks[static_cast<std::size_t>(place)];
}

std::int32_t VoxelBlocks3D::pack(const Level& level, std::size_t place) const noexcept {
    const int index = static_cast<int>(place);
    const std::array<int, 3> image{index % counts[0], (index / counts[0]) % counts[1], index / (counts[0] * counts[1])};
    std::array<int, 3> local{};
    for (std::size_t axis = 0; axis < 3; ++axis) {
        local[axis] = wrap(image[axis] - level.corner[axis], axis);
    }

    return local[0] | (local[1] << 8) | (local[2] << 16);
}

VoxelBlocks3D::Level& VoxelBlocks3D::findTurn(std::size_t position, std::size_t& place) noexcept {
    place = position % total;
    return levels[kLevels - 1 - position / total];
}

VoxelBlocks3D::Range VoxelBlocks3D::getCovered(int level) const noexcept {
    const std::array<std::int64_t, 3>& corner = levels[static_cast<std::size_t>(level)].corner;
    return {.first = corner, .end = {corner[0] + counts[0], corner[1] + counts[1], corner[2] + counts[2]}};
}

bool VoxelBlocks3D::isChanging() const noexcept {
    return std::ranges::any_of(levels, [](const Level& level) { return !level.lit.empty(); });
}

void VoxelBlocks3D::follow(const math::DVec3& point) {
    const std::array<double, 3> places{point.x, point.y, point.z};
    for (int index = 0; index < kLevels; ++index) {
        Level& level = levels[static_cast<std::size_t>(index)];
        const Range before = getCovered(index);
        for (std::size_t axis = 0; axis < 3; ++axis) {
            const double corner = places[axis] / getBlockSize(index) - counts[axis] * 0.5;
            if (!placed || std::abs(corner - static_cast<double>(level.corner[axis])) > kSlack) {
                level.corner[axis] = std::llround(corner);
            }
        }

        const Range now = getCovered(index);
        if (now.first == before.first) {
            continue;
        }

        // The blocks that enter take the places of those that left, whose voxels say nothing of them.
        moved = true;
        for (std::int64_t z = now.first[2]; z < now.end[2]; ++z) {
            for (std::int64_t y = now.first[1]; y < now.end[1]; ++y) {
                for (std::int64_t x = now.first[0]; x < now.end[0]; ++x) {
                    const bool stays = x >= before.first[0] && x < before.end[0] && y >= before.first[1] && y < before.end[1] && z >= before.first[2] && z < before.end[2];
                    if (!stays) {
                        at(level, {x, y, z}).held = kUnknown;
                    }
                }
            }
        }

        for (std::size_t axis = 0; axis < 3; ++axis) {
            level.held.first[axis] = std::max(level.held.first[axis], now.first[axis]);
            level.held.end[axis] = std::min(level.held.end[axis], now.end[axis]);
        }

        if (level.held.isEmpty()) {
            level.held = {};
        }
    }

    placed = true;
}

// A block adds up the digests of the surfaces that reach it, whose order says nothing, so only the blocks around a surface that changed ask for a fill.
void VoxelBlocks3D::findWanted(const World& world) {
    pending = 0;
    fullCount = 0;
    for (int index = 0; index < kLevels; ++index) {
        Level& level = levels[static_cast<std::size_t>(index)];
        for (Block& block : level.blocks) {
            block.wanted = 0;
        }

        const double size = getBlockSize(index);
        const float scale = static_cast<float>(1.0 / size);
        const math::DVec3 corner{static_cast<double>(level.corner[0]) * size, static_cast<double>(level.corner[1]) * size, static_cast<double>(level.corner[2]) * size};
        const math::Vec3 offset = (world.origin - corner).toVec3();
        for (const TraceScene3D::Surface& surface : world.surfaces) {
            const math::Vec3 low = (surface.box.min + offset) * scale;
            const math::Vec3 high = (surface.box.max + offset) * scale;
            const std::array<float, 3> lows{low.x, low.y, low.z};
            const std::array<float, 3> highs{high.x, high.y, high.z};
            std::array<int, 3> first{};
            std::array<int, 3> last{};
            for (std::size_t axis = 0; axis < 3; ++axis) {
                const float count = static_cast<float>(counts[axis]);
                first[axis] = static_cast<int>(std::clamp(std::floor(lows[axis] - kReach), 0.0F, count));
                last[axis] = static_cast<int>(std::clamp(std::floor(highs[axis] + kReach), -1.0F, count - 1.0F));
            }

            for (int z = first[2]; z <= last[2]; ++z) {
                for (int y = first[1]; y <= last[1]; ++y) {
                    for (int x = first[0]; x <= last[0]; ++x) {
                        at(level, {level.corner[0] + x, level.corner[1] + y, level.corner[2] + z}).wanted += surface.digest | 1U;
                    }
                }
            }
        }

        level.unknown = 0;
        for (Block& block : level.blocks) {
            if (block.wanted != 0) {
                core::Fnv1a<std::uint64_t> digest;
                digest.mix(block.wanted);
                block.wanted = digest.getValue() == kUnknown ? 1 : digest.getValue();
            }

            pending += isPending(block) ? 1U : 0U;
            fullCount += isFull(block) ? 1U : 0U;
            level.unknown += block.held == kUnknown ? 1U : 0U;
        }
    }
}

void VoxelBlocks3D::plan(const World& world, int most) {
    ++turn;
    rest();
    beforePlan = getProgress();
    const bool listChanged = listKey != world.listKey;
    const bool changed = listChanged || textureKey != world.textureKey || lightKey != world.lightKey;
    const bool rescans = listChanged || textureKey != world.textureKey || moved;
    listKey = world.listKey;
    textureKey = world.textureKey;
    lightKey = world.lightKey;
    moved = false;
    if (rescans) {
        findWanted(world);
    }

    fill(most);
    if (changed || std::ranges::any_of(levels, [](const Level& level) { return !level.filled.empty(); })) {
        remaining = kRounds * static_cast<std::int64_t>(fullCount);
    }

    if (unvisited == 0 && !awaited) {
        awaited = kShownRounds * static_cast<std::int64_t>(fullCount);
    }

    light(most * kLitForEach);
    revision += isChanging() ? 1U : 0U;
}

void VoxelBlocks3D::fill(int most) {
    const std::size_t turns = total * kLevels;
    int budget = most * kFullPrice;
    for (std::size_t visited = 0; visited < turns && pending > 0 && budget > 0; ++visited) {
        std::size_t place = 0;
        Level& level = findTurn(fillTurn, place);
        fillTurn = (fillTurn + 1) % turns;
        unvisited -= unvisited > 0 ? 1U : 0U;
        Block& block = level.blocks[place];
        if (!isPending(block)) {
            continue;
        }

        const std::int32_t packed = pack(level, place);
        level.filled.push_back(packed);
        level.lit.push_back(packed);
        level.unknown -= block.held == kUnknown ? 1U : 0U;
        fullCount -= isFull(block) ? 1U : 0U;
        budget -= block.wanted != 0 ? kFullPrice : 1;
        block.held = block.wanted;
        block.textureKey = textureKey;
        block.filledTurn = turn;
        fullCount += isFull(block) ? 1U : 0U;
        --pending;
    }

    if (pending == 0) {
        unvisited = 0;
    }

    for (int index = 0; index < kLevels; ++index) {
        Level& level = levels[static_cast<std::size_t>(index)];
        if (level.unknown == 0) {
            level.held = getCovered(index);
        }
    }
}

void VoxelBlocks3D::light(int most) {
    const std::size_t turns = total * kLevels;
    int taken = 0;
    for (std::size_t visited = 0; visited < turns && taken < most && remaining > 0; ++visited) {
        std::size_t place = 0;
        Level& level = findTurn(lightTurn, place);
        lightTurn = (lightTurn + 1) % turns;
        const Block& block = level.blocks[place];
        if (!isFull(block)) {
            continue;
        }

        if (block.filledTurn != turn) {
            level.lit.push_back(pack(level, place));
        }

        ++taken;
        --remaining;
        if (awaited) {
            --*awaited;
        }
    }
}

VoxelBlocks3D::Progress VoxelBlocks3D::getProgress() const noexcept {
    Progress progress{.listKey = listKey, .textureKey = textureKey, .lightKey = lightKey, .fillTurn = fillTurn, .lightTurn = lightTurn, .unvisited = unvisited, .remaining = remaining, .awaited = awaited};
    std::ranges::transform(levels, progress.held.begin(), &Level::held);
    return progress;
}

// The voxels of a block that the plan filled may hold anything by now, so it waits for its surfaces again, which the next plan counts as it does after the levels moved.
void VoxelBlocks3D::takeBack() noexcept {
    for (std::size_t index = 0; index < levels.size(); ++index) {
        Level& level = levels[index];
        for (const std::int32_t packed : level.filled) {
            at(level, {level.corner[0] + (packed & 0xFF), level.corner[1] + ((packed >> 8) & 0xFF), level.corner[2] + (packed >> 16)}).held = kUnknown;
        }

        level.held = beforePlan.held[index];
    }

    listKey = beforePlan.listKey;
    textureKey = beforePlan.textureKey;
    lightKey = beforePlan.lightKey;
    fillTurn = beforePlan.fillTurn;
    lightTurn = beforePlan.lightTurn;
    unvisited = beforePlan.unvisited;
    remaining = beforePlan.remaining;
    awaited = beforePlan.awaited;
    moved = true;
    rest();
}

void VoxelBlocks3D::rest() noexcept {
    for (Level& level : levels) {
        level.filled.clear();
        level.lit.clear();
    }
}

void VoxelBlocks3D::clear() noexcept {
    rest();
    for (Level& level : levels) {
        level.held = {};
        level.unknown = total;
        std::ranges::fill(level.blocks, Block{});
    }

    ++revision;
    listKey = kUnknown;
    pending = total * kLevels;
    unvisited = pending;
    fullCount = 0;
    remaining = 0;
    awaited.reset();
}

} // namespace haylen::graphics3d
