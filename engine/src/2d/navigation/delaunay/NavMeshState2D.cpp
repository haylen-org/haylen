#include "2d/navigation/delaunay/NavMeshState2D.hpp"

#include <algorithm>
#include <cmath>
#include <exception>
#include <numbers>
#include <stdexcept>
#include <utility>

#include "haylen/math/Geometry2D.hpp"

namespace haylen::navigation2d {

std::uint8_t NavMesh2D::State::getArea(std::string_view name) const {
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

std::vector<std::uint8_t> NavMesh2D::State::mapAreas(const SourceGeometry2D& source) const {
    std::vector<std::uint8_t> mapped{SourceGeometry2D::kNoneArea};
    for (const std::string& name : source.getAreas()) {
        mapped.push_back(getArea(name));
    }

    return mapped;
}

void NavMesh2D::State::addSourceLinks(const SourceGeometry2D& source) {
    for (const NavLink2D& link : source.getLinks()) {
        const std::uint32_t id = nextLink++;
        links.emplace(id, MeshLink2D{.id = id, .link = link, .area = getArea(link.area)});
    }
}

std::unique_ptr<NavMesh2D::State> NavMesh2D::State::start(const SourceGeometry2D& source, const NavMeshSettings2D& settings) {
    settings.validate();
    if (source.isEmpty()) {
        throw std::invalid_argument("The geometry of a navigation mesh holds no polygons, so there is nothing to build.");
    }

    auto state = std::make_unique<State>();
    state->settings = settings;
    state->areas = source.getAreas();
    state->grid = TileGrid2D::make(settings.bounds.value_or(source.getBounds()), settings.tileSize);
    state->tiles.resize(state->grid.getTileCount());
    state->meshes.resize(state->grid.getTileCount());
    state->addSourceLinks(source);
    return state;
}

std::unique_ptr<NavMesh2D::State> NavMesh2D::State::bake(const SourceGeometry2D& source, const NavMeshSettings2D& settings) {
    std::unique_ptr<State> state = start(source, settings);
    for (std::size_t tile = 0; tile < state->tiles.size(); ++tile) {
        const math::Vec2 min = state->grid.getTileMin(tile);
        const math::Vec2 max = state->grid.getTileMax(tile);
        state->tiles[tile].sources = NavTile2D::clip(source.getPolygons(), min, max);
        state->meshes[tile] = NavTile2D::build(min, max, state->tiles[tile].sources, {});
        state->meshes[tile].generation = 1;
    }

    return state;
}

void NavMesh2D::State::bakeAsync(core::JobSystem& jobs, std::shared_ptr<const SourceGeometry2D> source, const NavMeshSettings2D& settings, BuildCallback callback) {
    auto bake = std::make_shared<Bake>();
    bake->jobs = &jobs;
    bake->state = start(*source, settings);
    bake->source = std::move(source);
    bake->callback = std::move(callback);

    // The job of the last tile takes the state away, so the loop counts the tiles before it posts the first job.
    const std::size_t tileCount = bake->state->tiles.size();
    bake->remaining = tileCount;
    for (std::size_t tile = 0; tile < tileCount; ++tile) {
        jobs.schedule([bake, tile] { bakeTile(bake, tile); });
    }
}

void NavMesh2D::State::bakeTile(const std::shared_ptr<Bake>& bake, std::size_t index) {
    State& state = *bake->state;
    try {
        const math::Vec2 min = state.grid.getTileMin(index);
        const math::Vec2 max = state.grid.getTileMax(index);
        state.tiles[index].sources = NavTile2D::clip(bake->source->getPolygons(), min, max);
        state.meshes[index] = NavTile2D::build(min, max, state.tiles[index].sources, {});
        state.meshes[index].generation = 1;
    } catch (const std::exception& exception) {
        const std::scoped_lock lock(bake->mutex);
        if (bake->error.empty()) {
            bake->error = exception.what();
        }
    }

    if (bake->remaining.fetch_sub(1, std::memory_order_acq_rel) == 1) {
        deliverBake(bake);
    }
}

void NavMesh2D::State::deliverBake(const std::shared_ptr<Bake>& bake) {
    auto result = std::make_shared<core::JobSystem::Result<NavMesh2D>>();
    if (bake->error.empty()) {
        result->value.emplace(NavMesh2D(std::move(bake->state)));
    } else {
        result->error = bake->error;
    }

    bake->jobs->postToFrame([bake, result] { bake->callback(std::move(*result)); });
}

std::unique_ptr<NavMesh2D::State> NavMesh2D::State::make(NavMeshFile2D::Contents contents) {
    auto state = std::make_unique<State>();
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

NavMeshFile2D::Contents NavMesh2D::State::getContents() const {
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

void NavMesh2D::State::requireObstacle(const NavObstacle2D& obstacle) {
    if (!obstacle.position.isFinite() || !std::isfinite(obstacle.rotation)) {
        throw std::invalid_argument("The position and the rotation of an obstacle must be finite numbers.");
    }

    switch (obstacle.shape) {
    case NavObstacle2D::Shape::Circle:
        if (!std::isfinite(obstacle.radius) || obstacle.radius <= 0.0F) {
            throw std::invalid_argument("The radius of a circle obstacle must be a finite number above zero.");
        }
        return;
    case NavObstacle2D::Shape::Box:
        if (!obstacle.halfExtents.isFinite() || obstacle.halfExtents.x <= 0.0F || obstacle.halfExtents.y <= 0.0F) {
            throw std::invalid_argument("The half extents of a box obstacle must be finite numbers above zero.");
        }
        return;
    case NavObstacle2D::Shape::Polygon:
        if (obstacle.points.size() < 3 || obstacle.points.size() > NavObstacle2D::kMaxPoints) {
            throw std::invalid_argument("A polygon obstacle needs from 3 to 256 points.");
        }
        for (const math::Vec2 point : obstacle.points) {
            if (!point.isFinite()) {
                throw std::invalid_argument("The points of a polygon obstacle must be finite numbers.");
            }
        }
        return;
    }
}

std::vector<math::Vec2> NavMesh2D::State::getOutline(const NavObstacle2D& obstacle) {
    std::vector<math::Vec2> outline;
    switch (obstacle.shape) {
    case NavObstacle2D::Shape::Circle: {
        // The sides of the polygon touch the circle, so no part of the circle stays walkable.
        const auto sides = static_cast<float>(SourceGeometry2D::kShapeSegments);
        const float step = std::numbers::pi_v<float> * 2.0F / sides;
        const float reach = obstacle.radius / std::cos(step * 0.5F);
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

std::vector<std::vector<math::Vec2>> NavMesh2D::State::collectObstacles(std::size_t tile) const {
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

NavMesh2D::State::Built NavMesh2D::State::buildTile(Work work) {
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

const NavGraph2D& NavMesh2D::State::getGraph() {
    if (stale) {
        std::vector<MeshLink2D> joined;
        joined.reserve(links.size());
        for (const auto& [id, link] : links) {
            joined.push_back(link);
        }
        graph.build(meshes, joined, grid.bounds);
        stale = false;
    }

    return graph;
}

NavMesh2D::State::Work NavMesh2D::State::prepare(std::size_t index) {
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

void NavMesh2D::State::place(std::size_t index, Built built) {
    // A generation of 16 bits that skips 0 keeps the references of the tile apart from those of the triangles it replaces.
    const std::uint32_t generation = meshes[index].generation % 0xFFFFU + 1U;
    tiles[index].sources = std::move(built.sources);
    tiles[index].carved = built.carved;
    meshes[index] = std::move(built.mesh);
    meshes[index].generation = generation;
    stale = true;
}

void NavMesh2D::State::notify(const std::string& error) {
    const std::vector<std::function<void(std::string)>> waiting = std::exchange(waiters, {});
    for (const std::function<void(std::string)>& waiter : waiting) {
        waiter(error);
    }
}

void NavMesh2D::State::finish(std::size_t index, core::JobSystem::Result<Built> result) {
    Tile& tile = tiles[index];
    tile.building = false;

    std::string error = std::move(result.error);
    if (result.value) {
        place(index, std::move(*result.value));
    }
    if (!tile.dirty) {
        --pending;
    }

    if (!error.empty()) {
        if (waiters.empty()) {
            throw std::runtime_error(error);
        }

        notify(error);
        return;
    }

    if (pending == 0 && !linksChanged) {
        notify({});
    }
}

void NavMesh2D::State::markTiles(const math::Rect2D& area, const std::shared_ptr<const SourceGeometry2D>& source) {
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

void NavMesh2D::State::markTile(std::size_t index) {
    Tile& tile = tiles[index];
    if (!tile.dirty && !tile.building) {
        ++pending;
    }
    if (!tile.dirty) {
        tile.dirty = true;
        dirtyTiles.push_back(index);
    }
}

} // namespace haylen::navigation2d
