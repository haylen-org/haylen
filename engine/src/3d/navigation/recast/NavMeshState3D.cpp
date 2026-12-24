#include "3d/navigation/recast/NavMeshState3D.hpp"

#include <atomic>
#include <cmath>
#include <exception>
#include <mutex>
#include <stdexcept>
#include <utility>

#include "3d/navigation/recast/DetourVector3D.hpp"
#include "3d/navigation/recast/NavMeshBackend3D.hpp"
#include "3d/navigation/recast/TileBaker3D.hpp"
#include "3d/navigation/recast/TileIndex3D.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/Result.hpp"

namespace haylen::navigation3d::recast {

std::uint8_t NavMeshState3D::getArea(std::string_view name) const {
    if (name == SourceGeometry3D::kNone) {
        return SourceGeometry3D::kNoneArea;
    }

    for (std::size_t index = 0; index < areas.size(); ++index) {
        if (areas[index] == name) {
            return static_cast<std::uint8_t>(index + 1);
        }
    }

    throw std::invalid_argument("The navigation mesh has no area \"" + std::string(name) + "\". Name it in the geometry that the mesh bakes from.");
}

NavMeshState3D::Built NavMeshState3D::buildColumn(const NavMeshSettings3D& settings, const TileGrid3D& grid, Work work) {
    Built built;
    if (work.source) {
        std::vector<std::int32_t> triangles;
        TileIndex3D::collect(*work.source, grid, settings.cellSize, work.x, work.z, triangles);
        TileBaker3D baker(settings, grid);
        TileBaker3D::Column column = baker.bake(*work.source, triangles, work.x, work.z);
        built.baked = true;
        built.meshes = std::move(column.meshes);
        built.layers = std::move(column.layers);
    } else {
        built.meshes = std::move(work.meshes);
        built.layers = std::move(work.layers);
    }

    TileAssembler3D assembler(settings);
    for (const TileMesh3D& mesh : built.meshes) {
        built.tiles.push_back(assembler.assemble(mesh, work.links));
    }
    for (const TileLayer3D& layer : built.layers) {
        built.tiles.push_back(assembler.assemble(layer, work.obstacles, work.links));
    }

    return built;
}

std::unique_ptr<NavMeshState3D> NavMeshState3D::bake(const SourceGeometry3D& source, const NavMeshSettings3D& settings) {
    auto state = std::make_unique<NavMeshState3D>();
    state->settings = settings;
    state->areas = source.getAreas();
    state->grid = TileGrid3D::make(settings, settings.bounds.value_or(source.getBounds()));
    state->columns.resize(state->grid.getColumnCount());
    state->addSourceLinks(source);

    const TileIndex3D index(source, state->grid, settings.cellSize);
    TileBaker3D baker(settings, state->grid);
    for (int z = 0; z < state->grid.rows; ++z) {
        for (int x = 0; x < state->grid.columns; ++x) {
            TileBaker3D::Column baked = baker.bake(source, index.getTriangles(x, z), x, z);
            Column& column = state->columns[state->grid.getIndex(x, z)];
            column.meshes = std::move(baked.meshes);
            column.layers = std::move(baked.layers);
        }
    }

    state->start();
    return state;
}

void NavMeshState3D::bakeAsync(core::JobSystem& jobs, std::shared_ptr<const SourceGeometry3D> source, const NavMeshSettings3D& settings, navigation3d::Backend3D::BakeCallback callback, core::Lifetime owner) {
    auto bake = std::make_shared<Bake>();
    bake->jobs = &jobs;
    bake->source = std::move(source);
    bake->callback = std::move(callback);
    bake->owner = std::move(owner);
    bake->state = std::make_unique<NavMeshState3D>();
    bake->state->settings = settings;
    jobs.schedule([bake] { indexBake(bake); }, {.owner = bake->owner});
}

void NavMeshState3D::indexBake(const std::shared_ptr<Bake>& bake) {
    try {
        NavMeshState3D& state = *bake->state;
        state.areas = bake->source->getAreas();
        state.grid = TileGrid3D::make(state.settings, state.settings.bounds.value_or(bake->source->getBounds()));
        state.columns.resize(state.grid.getColumnCount());
        state.addSourceLinks(*bake->source);
        bake->index = std::make_unique<TileIndex3D>(*bake->source, state.grid, state.settings.cellSize);
    } catch (const std::exception& exception) {
        bake->failure = core::Failure::from(exception);
        deliverBake(bake);
        return;
    }

    // The job of the last column takes the state away, so the loop counts the columns before it posts the first job and never reads the state again.
    const std::size_t columnCount = bake->state->columns.size();
    bake->remaining = columnCount;
    for (std::size_t column = 0; column < columnCount; ++column) {
        bake->jobs->schedule([bake, column] { bakeColumn(bake, column); }, {.owner = bake->owner});
    }
}

void NavMeshState3D::bakeColumn(const std::shared_ptr<Bake>& bake, std::size_t index) {
    NavMeshState3D& state = *bake->state;
    const int x = static_cast<int>(index % static_cast<std::size_t>(state.grid.columns));
    const int z = static_cast<int>(index / static_cast<std::size_t>(state.grid.columns));
    try {
        TileBaker3D baker(state.settings, state.grid);
        TileBaker3D::Column baked = baker.bake(*bake->source, bake->index->getTriangles(x, z), x, z);
        state.columns[index].meshes = std::move(baked.meshes);
        state.columns[index].layers = std::move(baked.layers);
    } catch (const std::exception& exception) {
        const std::scoped_lock lock(bake->mutex);
        if (!bake->failure) {
            bake->failure = core::Failure::from(exception);
        }
    }

    // The job of the last column to finish makes the mesh, once every column wrote what it baked.
    if (bake->remaining.fetch_sub(1, std::memory_order_acq_rel) == 1) {
        deliverBake(bake);
    }
}

void NavMeshState3D::deliverBake(const std::shared_ptr<Bake>& bake) {
    using Baked = core::Result<std::unique_ptr<navigation3d::NavMeshBackend3D>>;
    // clang-format off
    auto result = std::make_shared<Baked>(bake->failure ? Baked(*bake->failure) : Baked::attempt([&bake] {
        bake->state->start();
        return std::make_unique<NavMeshBackend3D>(std::move(bake->state));
    }));
    // clang-format on
    bake->jobs->postToFrame([bake, result] { bake->callback(std::move(*result)); }, bake->owner);
}

void NavMeshState3D::addSourceLinks(const SourceGeometry3D& source) {
    for (const NavLink3D& link : source.getLinks()) {
        const std::uint32_t id = nextLink++;
        links.emplace(id, MeshLink3D{.id = id, .link = link, .area = getArea(link.area)});
    }
}

std::unique_ptr<NavMeshState3D> NavMeshState3D::make(const NavMeshFile3D::Contents& contents) {
    auto state = std::make_unique<NavMeshState3D>();
    state->settings = contents.settings;
    state->areas = contents.areas;
    state->grid = TileGrid3D::make(contents.settings, contents.bounds);
    state->columns.resize(state->grid.getColumnCount());
    for (const MeshLink3D& link : contents.links) {
        state->links.emplace(link.id, link);
        state->nextLink = std::max(state->nextLink, link.id + 1);
    }
    for (const TileMesh3D& mesh : contents.meshes) {
        state->columns[state->grid.getIndex(mesh.x, mesh.z)].meshes.push_back(mesh);
    }
    for (const TileLayer3D& layer : contents.layers) {
        state->columns[state->grid.getIndex(layer.x, layer.z)].layers.push_back(layer);
    }

    state->start();
    return state;
}

NavMeshFile3D::Contents NavMeshState3D::getContents() const {
    NavMeshFile3D::Contents contents{.settings = settings, .bounds = grid.bounds, .areas = areas, .links = {}, .meshes = {}, .layers = {}};
    for (const auto& [id, link] : links) {
        contents.links.push_back(link);
    }
    for (const Column& column : columns) {
        contents.meshes.insert(contents.meshes.end(), column.meshes.begin(), column.meshes.end());
        contents.layers.insert(contents.layers.end(), column.layers.begin(), column.layers.end());
    }

    return contents;
}

void NavMeshState3D::start() {
    std::size_t layers = 0;
    for (const Column& column : columns) {
        layers += column.layers.size();
    }

    // A mesh without obstacles keeps one tile in each column, and a mesh with obstacles keeps room for floors that rebuilds add.
    const std::size_t maxTiles = settings.obstacles ? layers + columns.size() * kLayerHeadroom : columns.size();
    dtNavMeshParams params{};
    params.orig[0] = grid.bounds.min.x;
    params.orig[1] = grid.bounds.min.y;
    params.orig[2] = grid.bounds.min.z;
    params.tileWidth = grid.tileWorld;
    params.tileHeight = grid.tileWorld;
    params.maxTiles = static_cast<int>(maxTiles);
    params.maxPolys = 0xFFFF;

    mesh.reset(dtAllocNavMesh());
    if (mesh == nullptr || dtStatusFailed(mesh->init(&params))) {
        throw std::runtime_error("A navigation mesh did not start, since the system ran out of memory.");
    }

    TileAssembler3D assembler(settings);
    for (std::size_t index = 0; index < columns.size(); ++index) {
        const int x = static_cast<int>(index % static_cast<std::size_t>(grid.columns));
        const int z = static_cast<int>(index / static_cast<std::size_t>(grid.columns));
        const std::vector<MeshLink3D> columnLinks = collectLinks(x, z);
        Built built;
        for (const TileMesh3D& tileMesh : columns[index].meshes) {
            built.tiles.push_back(assembler.assemble(tileMesh, columnLinks));
        }
        for (const TileLayer3D& layer : columns[index].layers) {
            built.tiles.push_back(assembler.assemble(layer, {}, columnLinks));
        }
        place(index, std::move(built));
    }
}

std::vector<MeshLink3D> NavMeshState3D::collectLinks(int x, int z) const {
    std::vector<MeshLink3D> found;
    const math::Box3D ground = grid.getColumnBounds(x, z);
    for (const auto& [id, link] : links) {
        const math::Vec3 start = link.link.start;
        if (start.x >= ground.min.x && start.x < ground.max.x && start.z >= ground.min.z && start.z < ground.max.z) {
            found.push_back(link);
        }
    }

    return found;
}

std::vector<NavObstacle3D> NavMeshState3D::collectObstacles(int x, int z) const {
    std::vector<NavObstacle3D> found;
    const math::Box3D reach = grid.getBakeBounds(x, z, settings.cellSize);
    for (const auto& [id, obstacle] : obstacles) {
        const math::Box3D bounds = getObstacleBounds(obstacle);
        if (bounds.min.x <= reach.max.x && bounds.max.x >= reach.min.x && bounds.min.z <= reach.max.z && bounds.max.z >= reach.min.z) {
            found.push_back(obstacle);
        }
    }

    return found;
}

NavMeshState3D::Work NavMeshState3D::prepare(std::size_t index) {
    Column& column = columns[index];
    Work work;
    work.x = static_cast<int>(index % static_cast<std::size_t>(grid.columns));
    work.z = static_cast<int>(index / static_cast<std::size_t>(grid.columns));
    work.source = std::move(column.source);
    if (!work.source) {
        work.meshes = column.meshes;
        work.layers = column.layers;
    }

    work.links = collectLinks(work.x, work.z);
    work.obstacles = collectObstacles(work.x, work.z);

    column.dirty = false;
    column.building = true;
    return work;
}

void NavMeshState3D::place(std::size_t index, Built built) {
    Column& column = columns[index];
    if (built.baked) {
        column.meshes = std::move(built.meshes);
        column.layers = std::move(built.layers);
    }

    for (const dtTileRef tile : column.tiles) {
        mesh->removeTile(tile, nullptr, nullptr);
    }
    column.tiles.clear();

    for (TileAssembler3D::Tile& tile : built.tiles) {
        if (tile.data == nullptr) {
            continue;
        }

        dtTileRef reference = 0;
        if (dtStatusFailed(mesh->addTile(tile.data.get(), tile.size, DT_TILE_FREE_DATA, 0, &reference))) {
            const int x = static_cast<int>(index % static_cast<std::size_t>(grid.columns));
            const int z = static_cast<int>(index / static_cast<std::size_t>(grid.columns));
            throw std::runtime_error("The tile " + std::to_string(x) + ", " + std::to_string(z) + " of a navigation mesh has more floors than the mesh keeps room for. Bake the mesh again with the geometry that adds them.");
        }

        static_cast<void>(tile.data.release());
        column.tiles.push_back(reference);
    }
}

void NavMeshState3D::notify(const core::Result<void>& result) {
    const std::vector<Waiter> waiting = std::exchange(waiters, {});
    for (const Waiter& waiter : waiting) {
        if (!waiter.owner.isEnded()) {
            waiter.callback(result);
        }
    }
}

void NavMeshState3D::finish(std::size_t index, core::Result<Built> result) {
    Column& column = columns[index];
    column.building = false;

    core::Result<void> placed = result.isOk() ? core::Result<void>::attempt([&] { place(index, std::move(result).getValue()); }) : core::Result<void>(std::move(result).getFailure());
    if (!column.dirty) {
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

    if (pending == 0) {
        notify(core::Result<void>());
    }
}

void NavMeshState3D::markColumns(const math::Box3D& area, const std::shared_ptr<const SourceGeometry3D>& source) {
    // Every column whose border reaches the area changes, so the edges of neighboring tiles keep meeting.
    const float border = static_cast<float>(grid.borderCells) * settings.cellSize;
    const TileGrid3D::Range range = grid.getRange(area.expanded(border));
    for (int z = range.minZ; z <= range.maxZ; ++z) {
        for (int x = range.minX; x <= range.maxX; ++x) {
            const std::size_t index = grid.getIndex(x, z);
            if (source) {
                columns[index].source = source;
            }
            markColumn(index);
        }
    }
}

void NavMeshState3D::markColumn(std::size_t index) {
    Column& column = columns[index];
    if (!column.dirty && !column.building) {
        ++pending;
    }
    if (!column.dirty) {
        column.dirty = true;
        dirtyColumns.push_back(index);
    }
}

void NavMeshState3D::markLinkColumn(const NavLink3D& link) {
    const TileGrid3D::Range range = grid.getRange({link.start, link.start});
    if (range.minX > range.maxX || range.minZ > range.maxZ) {
        return;
    }

    markColumn(grid.getIndex(range.minX, range.minZ));
}

math::Box3D NavMeshState3D::getObstacleBounds(const NavObstacle3D& obstacle) const noexcept {
    const float reach = settings.agentRadius;
    if (obstacle.shape == NavObstacle3D::Shape::Cylinder) {
        const float radius = obstacle.radius + reach;
        return {obstacle.position - math::Vec3{radius, settings.agentHeight, radius}, obstacle.position + math::Vec3{radius, obstacle.height, radius}};
    }

    // A box turned around the up axis reaches as far as the corners of its footprint at most.
    const float radius = math::Vec2{obstacle.halfExtents.x, obstacle.halfExtents.z}.getLength() + reach;
    const float half = std::fabs(obstacle.halfExtents.y);
    return {obstacle.position - math::Vec3{radius, half + settings.agentHeight, radius}, obstacle.position + math::Vec3{radius, half, radius}};
}

NavMesh3D::Location NavMeshState3D::locate(dtPolyRef polygon, const std::array<float, 3>& position) const {
    const dtMeshTile* tile = nullptr;
    const dtPoly* poly = nullptr;
    mesh->getTileAndPolyByRefUnsafe(polygon, &tile, &poly);
    return {.position = DetourVector3D::toVec3(position.data()), .polygon = polygon, .area = poly->getArea()};
}

dtNavMeshQuery& NavMeshState3D::getQuery(std::size_t maxNodes) {
    if (maxNodes == 0 || maxNodes > kMaxQueryNodes) {
        throw std::invalid_argument("A query of a navigation mesh visits from 1 to 65534 polygons, not " + std::to_string(maxNodes) + ".");
    }

    if (query == nullptr || queryNodes != maxNodes) {
        query.reset(dtAllocNavMeshQuery());
        if (query == nullptr || dtStatusFailed(query->init(mesh.get(), static_cast<int>(maxNodes)))) {
            query.reset();
            throw std::runtime_error("A query of a navigation mesh did not start, since the system ran out of memory.");
        }
        queryNodes = maxNodes;
    }

    return *query;
}

} // namespace haylen::navigation3d::recast
