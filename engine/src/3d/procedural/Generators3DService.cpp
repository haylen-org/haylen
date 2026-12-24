#include "3d/procedural/Generators3DService.hpp"

#include <algorithm>
#include <cstddef>
#include <type_traits>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/3d/procedural/TileRuleSet3D.hpp"
#include "haylen/3d/procedural/WaveFunctionCollapse3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::procedural3d {

void Generators3DService::start(core::Engine& owner) noexcept {
    engine = &owner;
}

void Generators3DService::stop() {
    alive.end();
    callbacks.clear();
}

template <typename Work, typename Answer> void Generators3DService::run(HaylenHandle waiting, HaylenOwner owner, Work work, Answer answer) {
    using Value = std::invoke_result_t<Work&>;
    // clang-format off
    static_cast<void>(engine->getJobs().run(std::move(work), [waiting, living = alive.getLifetime(), answer = std::move(answer)](const core::JobSystem::Result<Value>& result) {
        if (!living.isEnded()) {
            answer(waiting, result);
        }
    }, {.owner = engine->getKernel().getLifetimes().toLifetime(owner)}));
    // clang-format on
}

void Generators3DService::erode(const Generators3DClient::Heights& ground, const Generators3DClient::ErosionOptions& options, HaylenOwner owner, HaylenCallback eroded) {
    // clang-format off
    const auto answer = [this](HaylenHandle waiting, const core::JobSystem::Result<Worn>& result) {
        if (!result.isOk()) {
            callbacks.answer(waiting, Generators3DClient::Eroded{.outcome = Generators3DClient::Outcome::Failed, .message = result.error});
            return;
        }

        const Worn& worn = *result.value;
        callbacks.answer(waiting, Generators3DClient::Eroded{.outcome = Generators3DClient::Outcome::Completed, .heights = worn.heights, .worn = worn.marks.worn, .settled = worn.marks.settled});
    };
    callbacks.begin(eroded, engine->getKernel().getLifetimes(), owner, [&](HaylenHandle waiting) {
        run(waiting, owner, [input = GeneratorInputs3D::toGround(ground), wear = GeneratorInputs3D::toErosion(options)]() mutable {
            Erosion3D::Marks marks = Erosion3D::erode(input.heights, input.grid, wear);
            return Worn{.heights = std::move(input.heights), .marks = std::move(marks)};
        }, answer);
    });
    // clang-format on
}

void Generators3DService::collapseTiles(const Generators3DClient::TileRules& rules, const Generators3DClient::CollapseOptions& options, HaylenOwner owner, HaylenCallback collapsed) {
    // clang-format off
    callbacks.begin(collapsed, engine->getKernel().getLifetimes(), owner, [&](HaylenHandle waiting) {
        run(waiting, owner, [set = GeneratorInputs3D::toRules(rules), box = GeneratorInputs3D::toOptions(options), seed = options.seed] {
            math::Random random(seed);
            return WaveFunctionCollapse3D::generate(set.build(), box, random);
        }, [this](HaylenHandle handle, const core::JobSystem::Result<std::optional<TileGrid3D>>& result) { answerGrid(handle, result); });
    });
    // clang-format on
}

void Generators3DService::answerGrid(HaylenHandle waiting, const core::JobSystem::Result<std::optional<TileGrid3D>>& result) {
    if (!result.isOk()) {
        callbacks.answer(waiting, Generators3DClient::Collapsed{.outcome = Generators3DClient::Outcome::Failed, .message = result.error});
        return;
    }

    const std::optional<TileGrid3D>& grid = *result.value;
    if (!grid) {
        callbacks.answer(waiting, Generators3DClient::Collapsed{.outcome = Generators3DClient::Outcome::Unsolved, .message = "Every attempt to fit the tiles ran into a cell without a tile that fits. Allow more attempts, or loosen the rules, the border or the fixed cells."});
        return;
    }

    std::vector<std::int32_t> tiles;
    std::vector<std::int32_t> turns;
    tiles.reserve(grid->getTiles().size());
    turns.reserve(grid->getTiles().size());
    for (const TileGrid3D::Tile& tile : grid->getTiles()) {
        tiles.push_back(tile.tile);
        turns.push_back(tile.turns);
    }

    const Generators3DClient::TileGrid answer{.width = grid->getWidth(), .height = grid->getHeight(), .depth = grid->getDepth(), .tiles = tiles, .turns = turns};
    callbacks.answer(waiting, Generators3DClient::Collapsed{.outcome = Generators3DClient::Outcome::Completed, .grid = answer});
}

void Generators3DService::fillBlocks(const Generators3DClient::Heights& ground, const Generators3DClient::BlockOptions& options, HaylenOwner owner, HaylenCallback filled) {
    // clang-format off
    const auto answer = [this, width = ground.width, height = options.height, depth = ground.depth](HaylenHandle waiting, const core::JobSystem::Result<std::vector<std::int32_t>>& result) {
        if (!result.isOk()) {
            callbacks.answer(waiting, Generators3DClient::Filled{.outcome = Generators3DClient::Outcome::Failed, .message = result.error});
            return;
        }

        callbacks.answer(waiting, Generators3DClient::Filled{.outcome = Generators3DClient::Outcome::Completed, .blocks = {.width = width, .height = height, .depth = depth, .blocks = *result.value}});
    };
    callbacks.begin(filled, engine->getKernel().getLifetimes(), owner, [&](HaylenHandle waiting) {
        GeneratorInputs3D::Ground input = GeneratorInputs3D::toGround(ground);
        GeneratorInputs3D::BlockBox box = GeneratorInputs3D::toBox(options, input);
        run(waiting, owner, [input = std::move(input), box = std::move(box)] { return fill(input, box); }, answer);
    });
    // clang-format on
}

// The volume fills each column up to its height, since the layers count from there, and the box keeps the part that it holds.
std::vector<std::int32_t> Generators3DService::fill(const GeneratorInputs3D::Ground& ground, const GeneratorInputs3D::BlockBox& box) {
    VoxelVolume3D volume({.voxelSize = ground.grid.spacing});
    volume.fillGround({.x = box.first.x, .z = box.first.z, .width = ground.grid.width, .depth = ground.grid.depth, .bottom = box.first.y, .heights = ground.heights, .layers = box.layers});
    for (const VoxelVolume3D::Veins& veins : box.veins) {
        volume.fillVeins(veins);
    }

    const spatial3d::Cell size{ground.grid.width, box.height, ground.grid.depth};
    std::vector<std::int32_t> blocks(ground.heights.size() * static_cast<std::size_t>(box.height), VoxelVolume3D::kAir);
    for (const spatial3d::Cell& chunk : volume.getChunks()) {
        copyChunk(volume, chunk, box.first, size, blocks);
    }

    return blocks;
}

void Generators3DService::copyChunk(const VoxelVolume3D& volume, const spatial3d::Cell& chunk, const spatial3d::Cell& first, const spatial3d::Cell& size, std::span<std::int32_t> blocks) {
    const int side = volume.getOptions().chunkSize;
    const std::span<const VoxelVolume3D::Block> source = volume.getChunkBlocks(chunk);
    const spatial3d::Cell corner{chunk.x * side - first.x, chunk.y * side - first.y, chunk.z * side - first.z};
    const int left = std::max(corner.x, 0);
    const int right = std::min(corner.x + side, size.x);
    if (left >= right) {
        return;
    }

    for (int z = std::max(corner.z, 0); z < std::min(corner.z + side, size.z); ++z) {
        for (int y = std::max(corner.y, 0); y < std::min(corner.y + side, size.y); ++y) {
            const std::size_t from = (static_cast<std::size_t>(z - corner.z) * static_cast<std::size_t>(side) + static_cast<std::size_t>(y - corner.y)) * static_cast<std::size_t>(side) + static_cast<std::size_t>(left - corner.x);
            const std::size_t to = (static_cast<std::size_t>(z) * static_cast<std::size_t>(size.y) + static_cast<std::size_t>(y)) * static_cast<std::size_t>(size.x) + static_cast<std::size_t>(left);
            std::ranges::copy(source.subspan(from, static_cast<std::size_t>(right - left)), blocks.begin() + static_cast<std::ptrdiff_t>(to));
        }
    }
}

} // namespace haylen::procedural3d
