#include "2d/navigation/NavGrid2DBinding.hpp"

#include <array>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "2d/navigation/GridCellConverter.hpp"
#include "2d/navigation/ScriptedNavGrid2D.hpp"
#include "haylen/2d/navigation/FlowField2D.hpp"
#include "haylen/2d/navigation/HierarchicalPathfinder2D.hpp"
#include "haylen/2d/spatial/GridRay2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Cancellation.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Ray2D.hpp"
#include "math/Raycast2DBinding.hpp"

namespace haylen::lua {

template <> struct Type<lua::navigation2d::ScriptedNavGrid2D> {
    static constexpr const char* kName = "haylen.NavGrid2D";
    using Storage = lua::navigation2d::ScriptedNavGrid2D;
};

template <> struct Type<haylen::navigation2d::DijkstraMap2D> {
    static constexpr const char* kName = "haylen.DijkstraMap2D";
    using Storage = haylen::navigation2d::DijkstraMap2D;
};

template <> struct Type<haylen::navigation2d::FlowField2D> {
    static constexpr const char* kName = "haylen.FlowField2D";
    using Storage = haylen::navigation2d::FlowField2D;
};

template <> struct Type<haylen::navigation2d::HierarchicalPathfinder2D> {
    static constexpr const char* kName = "haylen.HierarchicalPathfinder2D";
    using Storage = haylen::navigation2d::HierarchicalPathfinder2D;
};

} // namespace haylen::lua

namespace haylen::lua::navigation2d {

haylen::navigation2d::NavGrid2D& NavGrid2DBinding::check(lua_State* L) {
    return lua::Userdata::check<ScriptedNavGrid2D>(L, 1).grid;
}

haylen::navigation2d::NavGrid2D::Cell NavGrid2DBinding::readCell(lua_State* L, int index) {
    return lua::Stack::read<haylen::navigation2d::NavGrid2D::Cell>(L, index);
}

haylen::navigation2d::GridSearch2D::Options NavGrid2DBinding::readPathOptions(lua_State* L, int index, std::span<const std::string_view> extra) {
    haylen::navigation2d::GridSearch2D::Options options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kPathFields, extra});
    fields.read("diagonal", options.diagonal);
    fields.read("smooth", options.smooth);
    fields.read("heuristic", options.heuristic);
    fields.read("weight", options.weight);
    fields.read("jumpPoint", options.jumpPoint);
    return options;
}

bool NavGrid2DBinding::readDiagonal(lua_State* L, int index, std::span<const std::string_view> extra) {
    bool diagonal = true;
    if (!lua_isnoneornil(L, index)) {
        luaL_checktype(L, index, LUA_TTABLE);
        const lua::Options fields(L, index, {kMapFields, extra});
        fields.read("diagonal", diagonal);
    }

    return diagonal;
}

std::vector<haylen::navigation2d::DijkstraMap2D::Source> NavGrid2DBinding::readSources(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const int list = lua_absindex(L, index);
    std::vector<haylen::navigation2d::DijkstraMap2D::Source> sources;
    const auto count = static_cast<lua_Integer>(luaL_len(L, list));
    for (lua_Integer element = 1; element <= count; ++element) {
        lua_rawgeti(L, list, element);
        haylen::navigation2d::DijkstraMap2D::Source source{.cell = lua::Stack::read<haylen::navigation2d::NavGrid2D::Cell>(L, -1)};
        if (lua_getfield(L, -1, "value") != LUA_TNIL) {
            source.value = lua::Stack::read<float>(L, -1);
        }

        lua_pop(L, 2);
        sources.push_back(source);
    }

    return sources;
}

void NavGrid2DBinding::pushPath(lua_State* L, std::span<const haylen::navigation2d::NavGrid2D::Cell> path) {
    if (path.empty()) {
        lua_pushnil(L);
        return;
    }

    lua_createtable(L, static_cast<int>(path.size()), 0);
    for (std::size_t index = 0; index < path.size(); ++index) {
        lua::Stack::push(L, path[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

template <typename T, typename... Args> T& NavGrid2DBinding::pushOwned(lua_State* L, int gridIndex, Args&&... args) {
    const int grid = lua_absindex(L, gridIndex);
    T& object = lua::Userdata::emplace<T>(L, std::forward<Args>(args)...);
    lua_pushvalue(L, grid);
    lua_setiuservalue(L, -2, 1);
    return object;
}

haylen::navigation2d::NavGrid2D& NavGrid2DBinding::ownerGrid(lua_State* L) {
    lua_getiuservalue(L, 1, 1);
    return lua::Userdata::check<ScriptedNavGrid2D>(L, -1).grid;
}

std::shared_ptr<const haylen::navigation2d::NavGrid2D> NavGrid2DBinding::snapshotOf(lua_State* L) {
    return lua::Userdata::check<ScriptedNavGrid2D>(L, 1).grid.getSnapshot();
}

// Every coroutine that awaits the promise receives its own copy of the value, which keeps the grid of the owner alive.
template <typename T> void NavGrid2DBinding::settleOwned(const lua::Promise& promise, const std::shared_ptr<lua::Reference>& owner, haylen::core::Result<T> result) {
    // clang-format off
    promise.settle(std::move(result), [owner](lua_State* state, const T& value) {
        owner->push(state);
        pushOwned<T>(state, -1, value);
        lua_remove(state, -2);
    });
    // clang-format on
}

// Creates a grid with `newGrid(width, height[, {topology = 'square', staggerX = false, staggerEven = false}])`.
int NavGrid2DBinding::newGrid(lua_State* L) {
    haylen::navigation2d::NavGrid2D::Layout layout;
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        const lua::Options fields(L, 3, {kGridFields});
        fields.read("topology", layout.topology);
        fields.read("staggerX", layout.staggerX);
        fields.read("staggerEven", layout.staggerEven);
    }

    lua::Userdata::emplace<ScriptedNavGrid2D>(L, ScriptedNavGrid2D{.grid = haylen::navigation2d::NavGrid2D(lua::Stack::read<int>(L, 1), lua::Stack::read<int>(L, 2), layout), .search = {}});
    return 1;
}

int NavGrid2DBinding::getWidth(lua_State* L) {
    lua::Stack::push(L, check(L).getWidth());
    return 1;
}

int NavGrid2DBinding::getHeight(lua_State* L) {
    lua::Stack::push(L, check(L).getHeight());
    return 1;
}

int NavGrid2DBinding::getTopology(lua_State* L) {
    lua::Stack::push(L, check(L).getLayout().topology);
    return 1;
}

int NavGrid2DBinding::isStaggerX(lua_State* L) {
    lua::Stack::push(L, check(L).getLayout().staggerX);
    return 1;
}

int NavGrid2DBinding::isStaggerEven(lua_State* L) {
    lua::Stack::push(L, check(L).getLayout().staggerEven);
    return 1;
}

int NavGrid2DBinding::hasUniformCost(lua_State* L) {
    lua::Stack::push(L, check(L).hasUniformCost());
    return 1;
}

int NavGrid2DBinding::getExpandedCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<ScriptedNavGrid2D>(L, 1).search.getExpandedCount());
    return 1;
}

int NavGrid2DBinding::contains(lua_State* L) {
    lua::Stack::push(L, check(L).contains(readCell(L, 2)));
    return 1;
}

int NavGrid2DBinding::setWalkable(lua_State* L) {
    ScriptedNavGrid2D& self = lua::Userdata::check<ScriptedNavGrid2D>(L, 1);
    self.grid.setWalkable(readCell(L, 2), lua::Stack::read<bool>(L, 3));
    return 0;
}

int NavGrid2DBinding::isWalkable(lua_State* L) {
    lua::Stack::push(L, check(L).isWalkable(readCell(L, 2)));
    return 1;
}

int NavGrid2DBinding::setCost(lua_State* L) {
    ScriptedNavGrid2D& self = lua::Userdata::check<ScriptedNavGrid2D>(L, 1);
    self.grid.setCost(readCell(L, 2), lua::Stack::read<float>(L, 3));
    return 0;
}

int NavGrid2DBinding::getCost(lua_State* L) {
    lua::Stack::push(L, check(L).getCost(readCell(L, 2)));
    return 1;
}

// Estimates the walk between two cells with `estimate(from, to, heuristic)`.
int NavGrid2DBinding::estimate(lua_State* L) {
    lua::Stack::push(L, check(L).estimate(readCell(L, 2), readCell(L, 3), lua::Stack::read<haylen::navigation2d::NavGrid2D::Heuristic>(L, 4)));
    return 1;
}

// Finds a path with `findPath(start, goal[, options])` and returns its cells and cost, or `nil` when there is none.
int NavGrid2DBinding::findPath(lua_State* L) {
    ScriptedNavGrid2D& self = lua::Userdata::check<ScriptedNavGrid2D>(L, 1);
    const std::span<const haylen::navigation2d::NavGrid2D::Cell> path = self.search.findPath(self.grid, readCell(L, 2), readCell(L, 3), readPathOptions(L, 4, {}));
    pushPath(L, path);

    if (path.empty()) {
        return 1;
    }

    lua::Stack::push(L, self.search.getCost());
    return 2;
}

// Returns a promise for the path of `findPath`, searched on the snapshot of the grid in the background.
int NavGrid2DBinding::findPathAsync(lua_State* L) {
    const haylen::navigation2d::NavGrid2D::Cell start = readCell(L, 2);
    const haylen::navigation2d::NavGrid2D::Cell goal = readCell(L, 3);
    const haylen::navigation2d::GridSearch2D::Options options = readPathOptions(L, 4, lua::Promise::kTieOptions);
    lua::Cancellation::check(L, 4);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);

    // clang-format off
    haylen::navigation2d::GridSearch2D::findPathAsync(engine.getJobs(), snapshotOf(L), start, goal, options, [promise](haylen::core::Result<std::vector<haylen::navigation2d::NavGrid2D::Cell>> result) {
        promise.settle(std::move(result), &pushPath);
    });
    // clang-format on
    promise.tie(L, 4, "grid:findPathAsync");
    promise.push(L);
    return 1;
}

int NavGrid2DBinding::lineOfSight(lua_State* L) {
    lua::Stack::push(L, check(L).hasLineOfSight(readCell(L, 2), readCell(L, 3)));
    return 1;
}

int NavGrid2DBinding::smoothPath(lua_State* L) {
    const haylen::navigation2d::NavGrid2D& grid = check(L);
    std::vector<haylen::navigation2d::NavGrid2D::Cell> path = lua::Stack::read<std::vector<haylen::navigation2d::NavGrid2D::Cell>>(L, 2);
    grid.smoothPath(path);
    lua::Stack::push(L, path);
    return 1;
}

// Casts a ray over the blocked cells of a square grid with `raycast(from, to, cellSize)`, where the cell size is a number or a `{width, height}` pair.
int NavGrid2DBinding::raycast(lua_State* L) {
    const haylen::navigation2d::NavGrid2D& grid = check(L);
    if (grid.getLayout().topology != haylen::navigation2d::NavGrid2D::Topology::Square) {
        throw std::runtime_error("Grid ray casts need a square grid.");
    }

    const haylen::math::Ray2D ray = haylen::math::Ray2D::between(lua::Stack::read<haylen::math::Vec2>(L, 2), lua::Stack::read<haylen::math::Vec2>(L, 3));
    const haylen::math::Vec2 cellSize = lua_type(L, 4) == LUA_TNUMBER ? haylen::math::Vec2{lua::Stack::read<float>(L, 4), lua::Stack::read<float>(L, 4)} : lua::Stack::read<haylen::math::Vec2>(L, 4);
    const std::optional<haylen::spatial2d::GridRay2D::Hit> hit = haylen::spatial2d::GridRay2D::cast(ray, cellSize, [&grid](haylen::spatial2d::Cell2D cell) { return !grid.isWalkable({cell.x, cell.y}); });
    if (!hit) {
        lua_pushnil(L);
        return 1;
    }

    lua::math::Raycast2DBinding::pushHit(L, {.point = hit->point, .normal = hit->normal, .distance = hit->distance}, ray.length);
    lua_pushinteger(L, hit->cell.x);
    lua_setfield(L, -2, "column");
    lua_pushinteger(L, hit->cell.y);
    lua_setfield(L, -2, "row");
    return 1;
}

// Computes a Dijkstra map with `dijkstraMap(sources[, {diagonal = true}])`, where `sources` is a list of `{x, y, value}` cells.
int NavGrid2DBinding::dijkstraMap(lua_State* L) {
    const haylen::navigation2d::NavGrid2D& grid = check(L);
    const std::vector<haylen::navigation2d::DijkstraMap2D::Source> sources = readSources(L, 2);
    const bool diagonal = readDiagonal(L, 3, {});
    haylen::navigation2d::DijkstraMap2D& map = pushOwned<haylen::navigation2d::DijkstraMap2D>(L, 1);
    map.compute(grid, sources, {.diagonal = diagonal});
    return 1;
}

// Returns a promise for the map of `dijkstraMap`, computed on the snapshot of the grid in the background.
int NavGrid2DBinding::dijkstraMapAsync(lua_State* L) {
    std::vector<haylen::navigation2d::DijkstraMap2D::Source> sources = readSources(L, 2);
    const bool diagonal = readDiagonal(L, 3, lua::Promise::kTieOptions);
    lua::Cancellation::check(L, 3);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto owner = std::make_shared<lua::Reference>(L, 1);

    // clang-format off
    haylen::navigation2d::DijkstraMap2D::computeAsync(engine.getJobs(), snapshotOf(L), std::move(sources), {.diagonal = diagonal}, [promise, owner](haylen::core::Result<haylen::navigation2d::DijkstraMap2D> result) {
        settleOwned(promise, owner, std::move(result));
    });
    // clang-format on
    promise.tie(L, 3, "grid:dijkstraMapAsync");
    promise.push(L);
    return 1;
}

// Computes a flow field toward the nearest of the goals with `flowField(goals[, {diagonal = true}])`.
int NavGrid2DBinding::flowField(lua_State* L) {
    const haylen::navigation2d::NavGrid2D& grid = check(L);
    const std::vector<haylen::navigation2d::NavGrid2D::Cell> goals = lua::Stack::read<std::vector<haylen::navigation2d::NavGrid2D::Cell>>(L, 2);
    const bool diagonal = readDiagonal(L, 3, {});
    haylen::navigation2d::FlowField2D& field = pushOwned<haylen::navigation2d::FlowField2D>(L, 1);
    field.compute(grid, goals, {.diagonal = diagonal});
    return 1;
}

// Returns a promise for the field of `flowField`, computed on the snapshot of the grid in the background.
int NavGrid2DBinding::flowFieldAsync(lua_State* L) {
    std::vector<haylen::navigation2d::NavGrid2D::Cell> goals = lua::Stack::read<std::vector<haylen::navigation2d::NavGrid2D::Cell>>(L, 2);
    const bool diagonal = readDiagonal(L, 3, lua::Promise::kTieOptions);
    lua::Cancellation::check(L, 3);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto owner = std::make_shared<lua::Reference>(L, 1);

    // clang-format off
    haylen::navigation2d::FlowField2D::computeAsync(engine.getJobs(), snapshotOf(L), std::move(goals), {.diagonal = diagonal}, [promise, owner](haylen::core::Result<haylen::navigation2d::FlowField2D> result) {
        settleOwned(promise, owner, std::move(result));
    });
    // clang-format on
    promise.tie(L, 3, "grid:flowFieldAsync");
    promise.push(L);
    return 1;
}

// Reads `{clusterSize = 16, diagonal = true}`, where `nil` gives the defaults.
haylen::navigation2d::HierarchicalPathfinder2D::Options NavGrid2DBinding::readHierarchyOptions(lua_State* L, int index, std::span<const std::string_view> extra) {
    haylen::navigation2d::HierarchicalPathfinder2D::Options options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kHierarchyFields, extra});
    fields.read("clusterSize", options.clusterSize);
    fields.read("diagonal", options.diagonal);
    return options;
}

// Builds a hierarchical path finder over the grid with `hierarchicalPathfinder([options])`.
int NavGrid2DBinding::hierarchicalPathfinder(lua_State* L) {
    const haylen::navigation2d::NavGrid2D& grid = check(L);
    pushOwned<haylen::navigation2d::HierarchicalPathfinder2D>(L, 1, grid, readHierarchyOptions(L, 2, {}));
    return 1;
}

// Returns a promise for the path finder of `hierarchicalPathfinder`, built from the snapshot of the grid in the background.
int NavGrid2DBinding::hierarchicalPathfinderAsync(lua_State* L) {
    const haylen::navigation2d::HierarchicalPathfinder2D::Options options = readHierarchyOptions(L, 2, lua::Promise::kTieOptions);
    lua::Cancellation::check(L, 2);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto owner = std::make_shared<lua::Reference>(L, 1);

    // clang-format off
    haylen::navigation2d::HierarchicalPathfinder2D::buildAsync(engine.getJobs(), snapshotOf(L), options, [promise, owner](haylen::core::Result<haylen::navigation2d::HierarchicalPathfinder2D> result) {
        settleOwned(promise, owner, std::move(result));
    });
    // clang-format on
    promise.tie(L, 2, "grid:hierarchicalPathfinderAsync");
    promise.push(L);
    return 1;
}

int NavGrid2DBinding::mapValue(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::navigation2d::DijkstraMap2D>(L, 1).getValue(readCell(L, 2)));
    return 1;
}

int NavGrid2DBinding::mapNext(lua_State* L) {
    const haylen::navigation2d::DijkstraMap2D& map = lua::Userdata::check<haylen::navigation2d::DijkstraMap2D>(L, 1);
    const haylen::navigation2d::NavGrid2D::Cell cell = readCell(L, 2);
    const std::optional<haylen::navigation2d::NavGrid2D::Cell> next = map.getNext(ownerGrid(L), cell);
    if (!next) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, next->x);
    lua::Stack::push(L, next->y);
    return 2;
}

int NavGrid2DBinding::mapFlee(lua_State* L) {
    haylen::navigation2d::DijkstraMap2D& map = lua::Userdata::check<haylen::navigation2d::DijkstraMap2D>(L, 1);
    const float coefficient = lua_isnoneornil(L, 2) ? -1.2F : lua::Stack::read<float>(L, 2);
    map.flee(ownerGrid(L), coefficient);
    return 0;
}

int NavGrid2DBinding::mapWidth(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::navigation2d::DijkstraMap2D>(L, 1).getWidth());
    return 1;
}

int NavGrid2DBinding::mapHeight(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::navigation2d::DijkstraMap2D>(L, 1).getHeight());
    return 1;
}

// Returns every value row by row, which suits drawing the map.
int NavGrid2DBinding::mapValues(lua_State* L) {
    const std::span<const float> values = lua::Userdata::check<haylen::navigation2d::DijkstraMap2D>(L, 1).getValues();
    lua_createtable(L, static_cast<int>(values.size()), 0);
    for (std::size_t index = 0; index < values.size(); ++index) {
        lua_pushnumber(L, values[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int NavGrid2DBinding::fieldNext(lua_State* L) {
    const std::optional<haylen::navigation2d::NavGrid2D::Cell> next = lua::Userdata::check<haylen::navigation2d::FlowField2D>(L, 1).getNext(readCell(L, 2));
    if (!next) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, next->x);
    lua::Stack::push(L, next->y);
    return 2;
}

int NavGrid2DBinding::fieldDirection(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::navigation2d::FlowField2D>(L, 1).getDirection(readCell(L, 2)));
    return 1;
}

int NavGrid2DBinding::fieldDistance(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::navigation2d::FlowField2D>(L, 1).getDistance(readCell(L, 2)));
    return 1;
}

int NavGrid2DBinding::fieldWidth(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::navigation2d::FlowField2D>(L, 1).getWidth());
    return 1;
}

int NavGrid2DBinding::fieldHeight(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::navigation2d::FlowField2D>(L, 1).getHeight());
    return 1;
}

int NavGrid2DBinding::hierarchyFindPath(lua_State* L) {
    haylen::navigation2d::HierarchicalPathfinder2D& hierarchy = lua::Userdata::check<haylen::navigation2d::HierarchicalPathfinder2D>(L, 1);
    const haylen::navigation2d::NavGrid2D::Cell start = readCell(L, 2);
    const haylen::navigation2d::NavGrid2D::Cell goal = readCell(L, 3);
    const std::span<const haylen::navigation2d::NavGrid2D::Cell> path = hierarchy.findPath(ownerGrid(L), start, goal);
    pushPath(L, path);

    if (path.empty()) {
        return 1;
    }

    lua::Stack::push(L, hierarchy.getCost());
    return 2;
}

// Rebuilds the clusters of the cells from `first` to `last` with `update(first, last)`, or of one cell with `update(cell)`.
int NavGrid2DBinding::hierarchyUpdate(lua_State* L) {
    haylen::navigation2d::HierarchicalPathfinder2D& hierarchy = lua::Userdata::check<haylen::navigation2d::HierarchicalPathfinder2D>(L, 1);
    const haylen::navigation2d::NavGrid2D::Cell first = readCell(L, 2);
    const haylen::navigation2d::NavGrid2D::Cell last = lua_isnoneornil(L, 3) ? first : readCell(L, 3);
    hierarchy.update(ownerGrid(L), first, last);
    return 0;
}

int NavGrid2DBinding::hierarchyRebuild(lua_State* L) {
    lua::Userdata::check<haylen::navigation2d::HierarchicalPathfinder2D>(L, 1).rebuild(ownerGrid(L));
    return 0;
}

int NavGrid2DBinding::hierarchyNodeCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::navigation2d::HierarchicalPathfinder2D>(L, 1).getNodeCount());
    return 1;
}

int NavGrid2DBinding::hierarchyClusterSize(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::navigation2d::HierarchicalPathfinder2D>(L, 1).getOptions().clusterSize);
    return 1;
}

int NavGrid2DBinding::hierarchyDiagonal(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::navigation2d::HierarchicalPathfinder2D>(L, 1).getOptions().diagonal);
    return 1;
}

void NavGrid2DBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newGrid", &lua::Binding::native<&newGrid>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

void NavGrid2DBinding::install(lua_State* L) {
    lua::ClassBuilder<ScriptedNavGrid2D>(L).property("width", &lua::Binding::native<&getWidth>).property("height", &lua::Binding::native<&getHeight>).property("topology", &lua::Binding::native<&getTopology>).property("staggerX", &lua::Binding::native<&isStaggerX>).property("staggerEven", &lua::Binding::native<&isStaggerEven>).property("uniformCost", &lua::Binding::native<&hasUniformCost>).property("expandedCount", &lua::Binding::native<&getExpandedCount>).function("contains", &lua::Binding::native<&contains>).function("setWalkable", &lua::Binding::native<&setWalkable>).function("walkable", &lua::Binding::native<&isWalkable>).function("setCost", &lua::Binding::native<&setCost>).function("cost", &lua::Binding::native<&getCost>).function("estimate", &lua::Binding::native<&estimate>).function("findPath", &lua::Binding::native<&findPath>).function("findPathAsync", &lua::Binding::native<&findPathAsync>).function("lineOfSight", &lua::Binding::native<&lineOfSight>).function("smoothPath", &lua::Binding::native<&smoothPath>).function("raycast", &lua::Binding::native<&raycast>).function("dijkstraMap", &lua::Binding::native<&dijkstraMap>).function("dijkstraMapAsync", &lua::Binding::native<&dijkstraMapAsync>).function("flowField", &lua::Binding::native<&flowField>).function("flowFieldAsync", &lua::Binding::native<&flowFieldAsync>).function("hierarchicalPathfinder", &lua::Binding::native<&hierarchicalPathfinder>).function("hierarchicalPathfinderAsync", &lua::Binding::native<&hierarchicalPathfinderAsync>).install();
    lua::ClassBuilder<haylen::navigation2d::DijkstraMap2D>(L).function("value", &lua::Binding::native<&mapValue>).function("next", &lua::Binding::native<&mapNext>).function("flee", &lua::Binding::native<&mapFlee>).function("values", &lua::Binding::native<&mapValues>).property("width", &lua::Binding::native<&mapWidth>).property("height", &lua::Binding::native<&mapHeight>).install();
    lua::ClassBuilder<haylen::navigation2d::FlowField2D>(L).function("next", &lua::Binding::native<&fieldNext>).function("direction", &lua::Binding::native<&fieldDirection>).function("distance", &lua::Binding::native<&fieldDistance>).property("width", &lua::Binding::native<&fieldWidth>).property("height", &lua::Binding::native<&fieldHeight>).install();
    lua::ClassBuilder<haylen::navigation2d::HierarchicalPathfinder2D>(L).function("findPath", &lua::Binding::native<&hierarchyFindPath>).function("update", &lua::Binding::native<&hierarchyUpdate>).function("rebuild", &lua::Binding::native<&hierarchyRebuild>).property("nodeCount", &lua::Binding::native<&hierarchyNodeCount>).property("clusterSize", &lua::Binding::native<&hierarchyClusterSize>).property("diagonal", &lua::Binding::native<&hierarchyDiagonal>).install();
}

} // namespace haylen::lua::navigation2d
