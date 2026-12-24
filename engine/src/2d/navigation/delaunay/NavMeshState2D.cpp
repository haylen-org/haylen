#include "2d/navigation/delaunay/NavMeshState2D.hpp"

#include <algorithm>
#include <exception>
#include <numbers>
#include <stdexcept>
#include <utility>

#include "2d/navigation/delaunay/NavMeshBackend2D.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::navigation2d::delaunay {

std::uint8_t NavMeshState2D::getArea(std::string_view name) const {
    if (name == SourceGeometry2D::kNone) {
        return SourceGeometry2D::kNoneArea;
    }

    for (std::size_t index = 0; index < areas.size(); ++index) {
        if (areas[index] == name) {
            return static_cast<std::uint8_t>(index + 1);
        }
    }

    throw std::invalid_argument("The navigation mesh has no area \"" + std::string(name) + "\". Name it in the geometry that the mesh builds from.");
}

std::vector<std::uint8_t> NavMeshState2D::mapAreas(const SourceGeometry2D& source) const {
    std::vector<std::uint8_t> mapped{SourceGeometry2D::kNoneArea};
    for (const std::string& name : source.getAreas()) {
        mapped.push_back(getArea(name));
    }

    return mapped;
}

void NavMeshState2D::addSourceLinks(const SourceGeometry2D& source) {
    for (const NavLink2D& link : source.getLinks()) {
        const std::uint32_t id = nextLink++;
        links.emplace(id, MeshLink2D{.id = id, .link = link, .area = getArea(link.area)});
    }
}

std::unique_ptr<NavMeshState2D> NavMeshState2D::start(const SourceGeometry2D& source, const NavMeshSettings2D& settings) {
    auto state = std::make_unique<NavMeshState2D>();
    state->settings = settings;
    state->areas = source.getAreas();
    state->grid = TileGrid2D::make(settings.bounds.value_or(source.getBounds()), settings.tileSize);
    state->tiles.resize(state->grid.getTileCount());
    state->meshes.resize(state->grid.getTileCount());
    state->addSourceLinks(source);
    return state;
}

std::unique_ptr<NavMeshState2D> NavMeshState2D::bake(const SourceGeometry2D& source, const NavMeshSettings2D& settings) {
    std::unique_ptr<NavMeshState2D> state = start(source, settings);
    for (std::size_t tile = 0; tile < state->tiles.size(); ++tile) {
        const math::Vec2 min = state->grid.getTileMin(tile);
        const math::Vec2 max = state->grid.getTileMax(tile);
        state->tiles[tile].sources = NavTile2D::clip(source.getPolygons(), min, max);
        state->meshes[tile] = NavTile2D::build(min, max, state->tiles[tile].sources, {});
        state->meshes[tile].generation = 1;
    }

    return state;
}

void NavMeshState2D::bakeAsync(core::JobSystem& jobs, std::shared_ptr<const SourceGeometry2D> source, const NavMeshSettings2D& settings, navigation2d::Backend2D::BakeCallback callback, core::Lifetime owner) {
    auto bake = std::make_shared<Bake>();
    bake->jobs = &jobs;
    bake->state = start(*source, settings);
    bake->source = std::move(source);
    bake->callback = std::move(callback);
    bake->owner = std::move(owner);

    // The job of the last tile takes the state away, so the loop counts the tiles before it posts the first job.
    const std::size_t tileCount = bake->state->tiles.size();
    bake->remaining = tileCount;
    for (std::size_t tile = 0; tile < tileCount; ++tile) {
        jobs.schedule([bake, tile] { bakeTile(bake, tile); }, {.owner = bake->owner});
    }
}

void NavMeshState2D::bakeTile(const std::shared_ptr<Bake>& bake, std::size_t index) {
    NavMeshState2D& state = *bake->state;
    try {
        const math::Vec2 min = state.grid.getTileMin(index);
        const math::Vec2 max = state.grid.getTileMax(index);
        state.tiles[index].sources = NavTile2D::clip(bake->source->getPolygons(), min, max);
        state.meshes[index] = NavTile2D::build(min, max, state.tiles[index].sources, {});
        state.meshes[index].generation = 1;
    } catch (const std::exception& exception) {
        const std::scoped_lock lock(bake->mutex);
        if (!bake->failure) {
            bake->failure = core::Failure::from(exception);
        }
    }

    if (bake->remaining.fetch_sub(1, std::memory_order_acq_rel) == 1) {
        deliverBake(bake);
    }
}

void NavMeshState2D::deliverBake(const std::shared_ptr<Bake>& bake) {
    using Baked = core::Result<std::unique_ptr<navigation2d::NavMeshBackend2D>>;
    auto result = std::make_shared<Baked>(bake->failure ? Baked(*bake->failure) : Baked(std::make_unique<NavMeshBackend2D>(std::move(bake->state))));
    bake->jobs->postToFrame([bake, result] { bake->callback(std::move(*result)); }, bake->owner);
}

std::unique_ptr<NavMeshState2D> NavMeshState2D::make(NavMeshFile2D::Contents contents) {
    auto state = std::make_unique<NavMeshState2D>();
    state->settings = contents.settings;
    state->areas = contents.areas;
    state->grid = TileGrid2D::make(contents.bounds, contents.settings.tileSize);
    state->tiles.resize(state->grid.getTileCount());
    state->meshes.resize(state->grid.getTileCount());
    for (const MeshLink2D& link : contents.links) {
        state->links.emplace(link.id, link);
        state->nextLink = std::max(state->nextLink, link.id + 1);
    }

    // The triangles of a file take their place as they are, so a mesh loads without triangulating its tiles.
    for (std::size_t tile = 0; tile < state->tiles.size(); ++tile) {
        state->tiles[tile].sources = std::move(contents.tiles[tile].sources);
        state->meshes[tile] = std::move(contents.tiles[tile].mesh);
        state->meshes[tile].generation = 1;
    }

    return state;
}

NavMeshFile2D::Contents NavMeshState2D::getContents() const {
    NavMeshFile2D::Contents contents{.settings = settings, .bounds = grid.bounds, .areas = areas, .links = {}, .tiles = {}};
    for (const auto& [id, link] : links) {
        contents.links.push_back(link);
    }
    // A tile that obstacles cut writes its triangles without them, as a file holds no obstacles.
    for (std::size_t index = 0; index < tiles.size(); ++index) {
        const Tile& tile = tiles[index];
        NavTile2D::Mesh mesh = tile.carved ? NavTile2D::build(grid.getTileMin(index), grid.getTileMax(index), tile.sources, {}) : meshes[index];
        contents.tiles.push_back({.sources = tile.sources, .mesh = std::move(mesh)});
    }

    return contents;
}

std::vector<math::Vec2> NavMeshState2D::getOutline(const NavObstacle2D& obstacle) {
    std::vector<math::Vec2> outline;
    switch (obstacle.shape) {
    case NavObstacle2D::Shape::Circle: {
        // The sides of the polygon touch the circle, so no part of the circle stays walkable.
        const auto sides = static_cast<float>(SourceGeometry2D::kShapeSegments);
        const float step = std::numbers::pi_v<float> * 2.0F / sides;
        const float reach = obstacle.radius / math::Math::cos(step * 0.5F);
        for (std::size_t index = 0; index < SourceGeometry2D::kShapeSegments; ++index) {
            outline.push_back(obstacle.position + math::Vec2::fromAngle(obstacle.rotation + step * static_cast<float>(index), reach));
        }
        break;
    }
    case NavObstacle2D::Shape::Box:
        for (const math::Vec2 corner : {math::Vec2{-1.0F, -1.0F}, math::Vec2{1.0F, -1.0F}, math::Vec2{1.0F, 1.0F}, math::Vec2{-1.0F, 1.0F}}) {
            outline.push_back(obstacle.position + (corner * obstacle.halfExtents).rotated(obstacle.rotation));
        }
        break;
    case NavObstacle2D::Shape::Polygon:
        for (const math::Vec2 point : obstacle.points) {
            outline.push_back(obstacle.position + point.rotated(obstacle.rotation));
        }
        break;
    }

    return outline;
}

std::vector<std::vector<math::Vec2>> NavMeshState2D::collectObstacles(std::size_t tile) const {
    const math::Rect2D reach = math::Rect2D::fromMinMax(grid.getTileMin(tile), grid.getTileMax(tile));
    std::vector<std::vector<math::Vec2>> found;
    for (const auto& [id, obstacle] : obstacles) {
        std::vector<math::Vec2> outline = getOutline(obstacle);
        if (math::Geometry2D::bounds(outline).intersects(reach)) {
            found.push_back(std::move(outline));
        }
    }

    return found;
}

NavMeshState2D::Built NavMeshState2D::buildTile(Work work) {
    Built built;
    if (work.source) {
        built.sources = NavTile2D::clip(work.source->getPolygons(), work.min, work.max);
        for (NavTile2D::Polygon& polygon : built.sources) {
            polygon.area = work.sourceAreas[polygon.area];
        }
    } else {
        built.sources = std::move(work.sources);
    }

    built.mesh = NavTile2D::build(work.min, work.max, built.sources, work.obstacles);
    built.carved = !work.obstacles.empty();
    return built;
}

const NavGraph2D& NavMeshState2D::getGraph() {
    if (stale) {
        std::vector<MeshLink2D> joined;
        joined.reserve(links.size());
        for (const auto& [id, link] : links) {
            joined.push_back(link);
        }
        graph.build(meshes, joined, grid.bounds);
        stale = false;
        ++graphVersion;
    }

    return graph;
}

NavMeshState2D::Work NavMeshState2D::prepare(std::size_t index) {
    Tile& tile = tiles[index];
    Work work;
    work.min = grid.getTileMin(index);
    work.max = grid.getTileMax(index);
    work.source = std::move(tile.source);
    work.sourceAreas = std::move(tile.sourceAreas);
    if (!work.source) {
        work.sources = tile.sources;
    }
    work.obstacles = collectObstacles(index);

    tile.dirty = false;
    tile.building = true;
    return work;
}

void NavMeshState2D::place(std::size_t index, Built built) {
    // A generation of 16 bits that skips 0 keeps the references of the tile apart from those of the triangles it replaces.
    const std::uint32_t generation = meshes[index].generation % 0xFFFFU + 1U;
    tiles[index].sources = std::move(built.sources);
    tiles[index].carved = built.carved;
    meshes[index] = std::move(built.mesh);
    meshes[index].generation = generation;
    stale = true;
}

void NavMeshState2D::notify(const core::Result<void>& result) {
    const std::vector<Waiter> waiting = std::exchange(waiters, {});
    for (const Waiter& waiter : waiting) {
        if (!waiter.owner.isEnded()) {
            waiter.callback(result);
        }
    }
}

void NavMeshState2D::finish(std::size_t index, core::Result<Built> result) {
    Tile& tile = tiles[index];
    tile.building = false;

    core::Result<void> placed = result.isOk() ? core::Result<void>::attempt([&] { place(index, std::move(result).getValue()); }) : core::Result<void>(std::move(result).getFailure());
    if (!tile.dirty) {
        --pending;
    }

    if (!placed.isOk()) {
        // A failure that only ended owners waited for still reaches the engine.
        std::erase_if(waiters, [](const Waiter& waiter) { return waiter.owner.isEnded(); });
        if (waiters.empty()) {
            throw std::runtime_error(placed.getFailure().message);
        }

        notify(placed);
        return;
    }

    if (pending == 0 && !linksChanged) {
        notify(core::Result<void>());
    }
}

void NavMeshState2D::markTiles(const math::Rect2D& area, const std::shared_ptr<const SourceGeometry2D>& source) {
    const TileGrid2D::Range range = grid.getRange(area);
    std::vector<std::uint8_t> sourceAreas;
    if (source) {
        sourceAreas = mapAreas(*source);
    }

    for (int y = range.minY; y <= range.maxY; ++y) {
        for (int x = range.minX; x <= range.maxX; ++x) {
            const auto index = static_cast<std::size_t>(y) * static_cast<std::size_t>(grid.columns) + static_cast<std::size_t>(x);
            if (source) {
                tiles[index].source = source;
                tiles[index].sourceAreas = sourceAreas;
            }
            markTile(index);
        }
    }
}

void NavMeshState2D::markTile(std::size_t index) {
    Tile& tile = tiles[index];
    if (!tile.dirty && !tile.building) {
        ++pending;
    }
    if (!tile.dirty) {
        tile.dirty = true;
        dirtyTiles.push_back(index);
    }
}

} // namespace haylen::navigation2d::delaunay
