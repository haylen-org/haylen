#include "3d/procedural/Generators3DService.hpp"

#include <algorithm>
#include <cstddef>
#include <type_traits>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/3d/procedural/BuildingMesher3D.hpp"
#include "haylen/3d/procedural/CityLayout3D.hpp"
#include "haylen/3d/procedural/LSystem3D.hpp"
#include "haylen/3d/procedural/SurfaceExtraction3D.hpp"
#include "haylen/3d/procedural/TileRuleSet3D.hpp"
#include "haylen/3d/procedural/TreeMesher3D.hpp"
#include "haylen/3d/procedural/WaveFunctionCollapse3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/math/Box3D.hpp"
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
    static_cast<void>(engine->getJobs().run(std::move(work), [waiting, living = alive.getLifetime(), answer = std::move(answer)](const core::Result<Value>& result) {
        if (!living.isEnded()) {
            answer(waiting, result);
        }
    }, {.owner = engine->getKernel().getLifetimes().toLifetime(owner)}));
    // clang-format on
}

template <typename Prepare> void Generators3DService::build(HaylenCallback built, HaylenOwner owner, const Prepare& prepare) {
    // clang-format off
    const auto answer = [this](HaylenHandle waiting, const core::Result<GeneratorAnswers3D::Mesh>& result) {
        if (!result.isOk()) {
            callbacks.answer(waiting, Generators3DClient::Built{.outcome = Generators3DClient::Outcome::Failed, .message = result.getFailure().message});
            return;
        }

        callbacks.answer(waiting, Generators3DClient::Built{.outcome = Generators3DClient::Outcome::Completed, .geometry = result.getValue().view()});
    };
    callbacks.begin(built, engine->getKernel().getLifetimes(), owner, [&](HaylenHandle waiting) {
        run(waiting, owner, [work = prepare()] { return GeneratorAnswers3D::Mesh(work()); }, answer);
    });
    // clang-format on
}

template <typename Prepare> void Generators3DService::grow(HaylenCallback grown, HaylenOwner owner, const Prepare& prepare) {
    // clang-format off
    const auto answer = [this](HaylenHandle waiting, const core::Result<GeneratorAnswers3D::Wood>& result) {
        if (!result.isOk()) {
            callbacks.answer(waiting, Generators3DClient::Grown{.outcome = Generators3DClient::Outcome::Failed, .message = result.getFailure().message});
            return;
        }

        callbacks.answer(waiting, Generators3DClient::Grown{.outcome = Generators3DClient::Outcome::Completed, .tree = result.getValue().view()});
    };
    callbacks.begin(grown, engine->getKernel().getLifetimes(), owner, [&](HaylenHandle waiting) {
        run(waiting, owner, [work = prepare()] { return GeneratorAnswers3D::Wood(work()); }, answer);
    });
    // clang-format on
}

void Generators3DService::erode(const Generators3DClient::Heights& ground, const Generators3DClient::ErosionOptions& options, HaylenOwner owner, HaylenCallback eroded) {
    // clang-format off
    const auto answer = [this](HaylenHandle waiting, const core::Result<Worn>& result) {
        if (!result.isOk()) {
            callbacks.answer(waiting, Generators3DClient::Eroded{.outcome = Generators3DClient::Outcome::Failed, .message = result.getFailure().message});
            return;
        }

        const Worn& worn = result.getValue();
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
        }, [this](HaylenHandle handle, const core::Result<std::optional<TileGrid3D>>& result) { answerGrid(handle, result); });
    });
    // clang-format on
}

void Generators3DService::answerGrid(HaylenHandle waiting, const core::Result<std::optional<TileGrid3D>>& result) {
    if (!result.isOk()) {
        callbacks.answer(waiting, Generators3DClient::Collapsed{.outcome = Generators3DClient::Outcome::Failed, .message = result.getFailure().message});
        return;
    }

    const std::optional<TileGrid3D>& grid = result.getValue();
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
    const auto answer = [this, width = ground.width, height = options.height, depth = ground.depth](HaylenHandle waiting, const core::Result<std::vector<std::int32_t>>& result) {
        if (!result.isOk()) {
            callbacks.answer(waiting, Generators3DClient::Filled{.outcome = Generators3DClient::Outcome::Failed, .message = result.getFailure().message});
            return;
        }

        callbacks.answer(waiting, Generators3DClient::Filled{.outcome = Generators3DClient::Outcome::Completed, .blocks = {.width = width, .height = height, .depth = depth, .blocks = result.getValue()}});
    };
    callbacks.begin(filled, engine->getKernel().getLifetimes(), owner, [&](HaylenHandle waiting) {
        GeneratorInputs3D::Ground input = GeneratorInputs3D::toGround(ground);
        GeneratorInputs3D::BlockBox box = GeneratorInputs3D::toBox(options, input);
        run(waiting, owner, [input = std::move(input), box = std::move(box)] { return fill(input, box); }, answer);
    });
    // clang-format on
}

void Generators3DService::meshBuilding(const Generators3DClient::BuildingOptions& options, HaylenOwner owner, HaylenCallback built) {
    // clang-format off
    build(built, owner, [&options] {
        return [building = MeshInputs3D::toBuilding(options)] { return BuildingMesher3D::build(building.plan, building.options); };
    });
    // clang-format on
}

void Generators3DService::planCity(const Generators3DClient::CityOptions& options, HaylenOwner owner, HaylenCallback planned) {
    // clang-format off
    const auto answer = [this](HaylenHandle waiting, const core::Result<GeneratorAnswers3D::City>& result) {
        if (!result.isOk()) {
            callbacks.answer(waiting, Generators3DClient::Planned{.outcome = Generators3DClient::Outcome::Failed, .message = result.getFailure().message});
            return;
        }

        callbacks.answer(waiting, result.getValue().view());
    };
    callbacks.begin(planned, engine->getKernel().getLifetimes(), owner, [&](HaylenHandle waiting) {
        run(waiting, owner, [city = MeshInputs3D::toCity(options)] {
            const CityLayout3D layout = city.plan();
            return GeneratorAnswers3D::City(layout, city.ground ? GeneratorAnswers3D::Mesh(layout.buildGround(*city.ground)) : GeneratorAnswers3D::Mesh());
        }, answer);
    });
    // clang-format on
}

void Generators3DService::growPlant(const Generators3DClient::PlantOptions& options, HaylenOwner owner, HaylenCallback grown) {
    // clang-format off
    grow(grown, owner, [&options] {
        return [plant = MeshInputs3D::toPlant(options), seed = options.seed] {
            math::Random random(seed);
            return LSystem3D::grow(plant, random);
        };
    });
    // clang-format on
}

void Generators3DService::growTree(const Generators3DClient::CrownOptions& options, HaylenOwner owner, HaylenCallback grown) {
    // clang-format off
    grow(grown, owner, [&options] {
        return [crown = MeshInputs3D::toCrown(options)] { return crown.grow(); };
    });
    // clang-format on
}

void Generators3DService::meshTree(const Generators3DClient::Tree& tree, const Generators3DClient::TreeMeshOptions& options, HaylenOwner owner, HaylenCallback built) {
    // clang-format off
    build(built, owner, [&tree, &options] {
        return [wood = MeshInputs3D::toTree(tree), look = MeshInputs3D::toLook(options), seed = options.seed] {
            math::Random random(seed);
            return TreeMesher3D::build(wood, look, random);
        };
    });
    // clang-format on
}

void Generators3DService::meshBlocks(const Generators3DClient::Blocks& blocks, const Generators3DClient::BlockMeshOptions& options, HaylenOwner owner, HaylenCallback built) {
    // clang-format off
    build(built, owner, [&blocks, &options] {
        return [box = MeshInputs3D::toBox(blocks, options)] { return box.build(); };
    });
    // clang-format on
}

void Generators3DService::editField(const Generators3DClient::Field& field, std::span<const HaylenProcedural3DGenerators3DFieldEdit> edits, HaylenOwner owner, HaylenCallback edited) {
    // clang-format off
    const auto answer = [this](HaylenHandle waiting, const core::Result<GeneratorAnswers3D::Samples>& result) {
        if (!result.isOk()) {
            callbacks.answer(waiting, Generators3DClient::Edited{.outcome = Generators3DClient::Outcome::Failed, .message = result.getFailure().message});
            return;
        }

        callbacks.answer(waiting, result.getValue().view());
    };
    callbacks.begin(edited, engine->getKernel().getLifetimes(), owner, [&](HaylenHandle waiting) {
        run(waiting, owner, [input = MeshInputs3D::toField(field), changes = MeshInputs3D::toEdits(edits)] { return edit(input, changes); }, answer);
    });
    // clang-format on
}

GeneratorAnswers3D::Samples Generators3DService::edit(const MeshInputs3D::Field& input, std::span<const DistanceField3D::Edit> edits) {
    DistanceField3D field = input.build();
    std::optional<math::Box3D> bounds;
    for (const DistanceField3D::Edit& change : edits) {
        const std::optional<math::Box3D> touched = field.apply(change);
        if (touched) {
            bounds = bounds ? bounds->merged(*touched) : *touched;
        }
    }

    return {field, bounds};
}

void Generators3DService::meshSurface(const Generators3DClient::Field& field, const Generators3DClient::SurfaceOptions& options, HaylenOwner owner, HaylenCallback built) {
    // clang-format off
    build(built, owner, [&field, &options] {
        return [input = MeshInputs3D::toField(field), surface = MeshInputs3D::toSurface(options)] { return SurfaceExtraction3D::extract(input.build(), surface); };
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

    const spatial3d::Cell3D size{ground.grid.width, box.height, ground.grid.depth};
    std::vector<std::int32_t> blocks(ground.heights.size() * static_cast<std::size_t>(box.height), VoxelVolume3D::kAir);
    for (const spatial3d::Cell3D& chunk : volume.getChunks()) {
        copyChunk(volume, chunk, box.first, size, blocks);
    }

    return blocks;
}

void Generators3DService::copyChunk(const VoxelVolume3D& volume, const spatial3d::Cell3D& chunk, const spatial3d::Cell3D& first, const spatial3d::Cell3D& size, std::span<std::int32_t> blocks) {
    const int side = volume.getOptions().chunkSize;
    const std::span<const VoxelVolume3D::Block> source = volume.getChunkBlocks(chunk);
    const spatial3d::Cell3D corner{chunk.x * side - first.x, chunk.y * side - first.y, chunk.z * side - first.z};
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
