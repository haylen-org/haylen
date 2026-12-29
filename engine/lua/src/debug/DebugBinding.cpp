#include "debug/DebugBinding.hpp"

#include <lua.hpp>

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "debug/ConsoleBinding.hpp"
#include "debug/CrashBinding.hpp"
#include "debug/DebugWindowBinding.hpp"
#include "debug/GpuCaptureBinding.hpp"
#include "debug/InspectorBinding.hpp"
#include "debug/TexturesBinding.hpp"
#include "debug/TraceBinding.hpp"
#include "development/Debugger.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/debug/DrawingDestination.hpp"
#include "haylen/debug/ProfileScope.hpp"
#include "haylen/debug/Profiler.hpp"
#include "haylen/debug/Stats.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/ui/layout/LayoutStats.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::debug {

haylen::debug::DebugPlugin& DebugBinding::getPlugin(lua_State* L) {
    return lua::Runtime::getEngine(L).getService<haylen::debug::DebugPlugin>();
}

// Picks what the statistics show with `setStatsMode('off')`, `'compact'` or `'full'`.
int DebugBinding::setStatsMode(lua_State* L) {
    getPlugin(L).setStatsMode(lua::Stack::read<haylen::debug::StatsDisplay::Mode>(L, 1));
    return 0;
}

int DebugBinding::statsMode(lua_State* L) {
    lua::Stack::push(L, getPlugin(L).getStatsMode());
    return 1;
}

// Shows or hides an item of the compact statistics with `setStatsItem(name, enabled)`.
int DebugBinding::setStatsItem(lua_State* L) {
    getPlugin(L).getStatsDisplay().setShowing(lua::Stack::read<std::string_view>(L, 1), lua::Stack::read<bool>(L, 2));
    return 0;
}

int DebugBinding::statsItem(lua_State* L) {
    lua::Stack::push(L, getPlugin(L).getStatsDisplay().isShowing(lua::Stack::read<std::string_view>(L, 1)));
    return 1;
}

int DebugBinding::statsItems(lua_State* L) {
    lua::Stack::push(L, getPlugin(L).getStatsDisplay().getItems());
    return 1;
}

// Picks the key that cycles the statistics with `setToggleKey(name)`, or turns the shortcut off with `nil`.
int DebugBinding::setToggleKey(lua_State* L) {
    const std::optional<haylen::input::Key> key = lua_isnoneornil(L, 1) ? std::nullopt : std::optional<haylen::input::Key>(lua::Stack::read<haylen::input::Key>(L, 1));
    getPlugin(L).setToggleKey(key);
    return 0;
}

int DebugBinding::toggleKey(lua_State* L) {
    lua::Stack::push(L, getPlugin(L).getToggleKey());
    return 1;
}

int DebugBinding::setDrawing(lua_State* L) {
    getPlugin(L).setDrawing(lua::Stack::read<std::string_view>(L, 1), lua::Stack::read<bool>(L, 2));
    return 0;
}

int DebugBinding::drawing(lua_State* L) {
    lua::Stack::push(L, getPlugin(L).isDrawing(lua::Stack::read<std::string_view>(L, 1)));
    return 1;
}

int DebugBinding::drawings(lua_State* L) {
    lua::Stack::push(L, getPlugin(L).getDrawings());
    return 1;
}

int DebugBinding::drawingNames(lua_State* L) {
    std::vector<std::string> names;
    getPlugin(L).readDrawingNames(names);
    lua::Stack::push(L, names);
    return 1;
}

int DebugBinding::setDrawKey(lua_State* L) {
    const std::optional<haylen::input::Key> key = lua_isnoneornil(L, 1) ? std::nullopt : std::optional<haylen::input::Key>(lua::Stack::read<haylen::input::Key>(L, 1));
    getPlugin(L).setDrawKey(key);
    return 0;
}

int DebugBinding::drawKey(lua_State* L) {
    lua::Stack::push(L, getPlugin(L).getDrawKey());
    return 1;
}

// Adds a drawer with `addDrawer(name, function(kind) ... end[, {owner = owner}])`, which draws into every canvas of 2D while the drawing is on, and receives the kind of the canvas. The views of 3D take the drawers of `graphics3d.addDebugDrawer`.
int DebugBinding::addDrawer(lua_State* L) {
    std::string name = lua::Stack::read<std::string>(L, 1);
    luaL_argcheck(L, !name.empty(), 1, "a drawing needs a name");
    luaL_checktype(L, 2, LUA_TFUNCTION);
    const int owner = lua::Owners::pushOwner(L, lua::Options::find(L, 3, {kOwnerFields}));

    auto function = std::make_shared<lua::Owners::Function>(L, 2, owner);
    lua_State* main = lua::Runtime::getMainThread(L);
    // clang-format off
    haylen::core::Connection connection = getPlugin(L).addDrawer(std::move(name), [function, main](const haylen::debug::DebugDrawClient& target) {
        const haylen::debug::DrawingDestination destination = target.getDestination();
        if (destination != haylen::debug::DrawingDestination::View && function->push(main)) {
            lua::Stack::push(main, haylen::core::EnumNames<haylen::debug::DrawingDestination>::name(destination));
            lua::Runtime::protectedCall(main, 1, 0);
        }
    });
    // clang-format on

    lua::Owners::pushConnection(L, owner, std::move(connection));
    return 1;
}

int DebugBinding::setObjectEvents(lua_State* L) {
    getPlugin(L).setObjectEvents(lua::Stack::read<bool>(L, 1));
    return 0;
}

int DebugBinding::objectEvents(lua_State* L) {
    lua::Stack::push(L, getPlugin(L).hasObjectEvents());
    return 1;
}

void DebugBinding::pushStats(lua_State* L, const haylen::debug::Stats& snapshot) {
    lua_createtable(L, 0, 9);

    lua_createtable(L, 0, 9);
    lua::Stack::push(L, snapshot.frame.fps);
    lua_setfield(L, -2, "fps");
    lua::Stack::push(L, snapshot.frame.milliseconds);
    lua_setfield(L, -2, "milliseconds");
    lua::Stack::push(L, snapshot.frame.average);
    lua_setfield(L, -2, "average");
    lua::Stack::push(L, snapshot.frame.minimum);
    lua_setfield(L, -2, "minimum");
    lua::Stack::push(L, snapshot.frame.maximum);
    lua_setfield(L, -2, "maximum");
    lua::Stack::push(L, snapshot.frame.onePercentLow);
    lua_setfield(L, -2, "onePercentLow");
    lua::Stack::push(L, snapshot.frame.fixedSteps);
    lua_setfield(L, -2, "fixedSteps");
    lua::Stack::push(L, snapshot.frame.droppedTime);
    lua_setfield(L, -2, "droppedTime");
    if (snapshot.frame.inputAge) {
        lua::Stack::push(L, *snapshot.frame.inputAge);
        lua_setfield(L, -2, "inputAge");
    }

    lua_setfield(L, -2, "frame");

    lua_createtable(L, 0, 4);
    lua::Stack::push(L, snapshot.eventLoop.budget);
    lua_setfield(L, -2, "budget");
    lua::Stack::push(L, snapshot.eventLoop.ran);
    lua_setfield(L, -2, "ran");
    lua::Stack::push(L, snapshot.eventLoop.pending);
    lua_setfield(L, -2, "pending");
    lua::Stack::push(L, snapshot.eventLoop.idle);
    lua_setfield(L, -2, "idle");
    lua_setfield(L, -2, "eventLoop");

    const std::span<const haylen::debug::Counters::Counter> rendering = snapshot.rendering.getCounters();
    lua_createtable(L, 0, static_cast<int>(rendering.size()));
    for (const haylen::debug::Counters::Counter& counter : rendering) {
        lua::Stack::push(L, counter.name);
        lua::Stack::push(L, counter.value);
        lua_rawset(L, -3);
    }

    lua_setfield(L, -2, "rendering");

    lua_createtable(L, 0, 9);
    lua::Stack::push(L, snapshot.memory.scripts);
    lua_setfield(L, -2, "scripts");
    lua::Stack::push(L, snapshot.memory.textures);
    lua_setfield(L, -2, "textures");
    lua::Stack::push(L, snapshot.memory.targets);
    lua_setfield(L, -2, "targets");
    lua::Stack::push(L, snapshot.memory.batches);
    lua_setfield(L, -2, "batches");
    lua::Stack::push(L, snapshot.memory.meshes);
    lua_setfield(L, -2, "meshes");
    lua::Stack::push(L, snapshot.memory.buffers);
    lua_setfield(L, -2, "buffers");
    lua::Stack::push(L, snapshot.memory.sounds);
    lua_setfield(L, -2, "sounds");
    lua::Stack::push(L, snapshot.memory.copies);
    lua_setfield(L, -2, "copies");
    lua::Stack::push(L, snapshot.memory.gpuSpare);
    lua_setfield(L, -2, "gpuSpare");
    lua_createtable(L, 0, static_cast<int>(snapshot.memory.tracked.size()));
    for (const haylen::core::MemoryClient::Category& category : snapshot.memory.tracked) {
        lua::Stack::push(L, haylen::core::Names::getText(category.name));
        lua_createtable(L, 0, 2);
        lua::Stack::push(L, category.bytes);
        lua_setfield(L, -2, "bytes");
        lua::Stack::push(L, category.peak);
        lua_setfield(L, -2, "peak");
        lua_rawset(L, -3);
    }

    lua_setfield(L, -2, "tracked");
    lua_setfield(L, -2, "memory");

    const haylen::debug::Stats::Counts& counts = snapshot.counts;
    lua_createtable(L, 0, 11);
    lua::Stack::push(L, counts.scenes);
    lua_setfield(L, -2, "scenes");
    lua::Stack::push(L, counts.tweens);
    lua_setfield(L, -2, "tweens");
    lua::Stack::push(L, counts.timers);
    lua_setfield(L, -2, "timers");
    lua::Stack::push(L, counts.voices);
    lua_setfield(L, -2, "voices");
    lua::Stack::push(L, counts.assetsCached);
    lua_setfield(L, -2, "assetsCached");
    lua::Stack::push(L, counts.assetsPending);
    lua_setfield(L, -2, "assetsPending");
    lua::Stack::push(L, counts.sockets);
    lua_setfield(L, -2, "sockets");
    lua::Stack::push(L, counts.bodies2d);
    lua_setfield(L, -2, "bodies2d");
    lua::Stack::push(L, counts.bodies3d);
    lua_setfield(L, -2, "bodies3d");
    lua::Stack::push(L, counts.contacts2d);
    lua_setfield(L, -2, "contacts2d");
    lua::Stack::push(L, counts.particles2d);
    lua_setfield(L, -2, "particles2d");
    lua_setfield(L, -2, "counts");

    const haylen::ui::LayoutStats& layout = snapshot.layout;
    lua_createtable(L, 0, 4);
    lua::Stack::push(L, layout.measures);
    lua_setfield(L, -2, "measures");
    lua::Stack::push(L, layout.cacheHits);
    lua_setfield(L, -2, "cacheHits");
    lua::Stack::push(L, layout.arranges);
    lua_setfield(L, -2, "arranges");
    lua_createtable(L, 0, 3);
    lua::Stack::push(L, layout.roots.area);
    lua_setfield(L, -2, "area");
    lua::Stack::push(L, layout.roots.environment);
    lua_setfield(L, -2, "environment");
    lua::Stack::push(L, layout.roots.change);
    lua_setfield(L, -2, "change");
    lua_setfield(L, -2, "roots");
    lua_setfield(L, -2, "layout");

    lua_createtable(L, 0, static_cast<int>(snapshot.pools.size()));
    for (const haylen::graphics::Device::Pool& pool : snapshot.pools) {
        lua_createtable(L, 0, 2);
        lua::Stack::push(L, pool.used);
        lua_setfield(L, -2, "used");
        lua::Stack::push(L, pool.size);
        lua_setfield(L, -2, "size");
        lua_setfield(L, -2, std::string(pool.name).c_str());
    }

    lua_setfield(L, -2, "pools");

    lua_createtable(L, 0, static_cast<int>(snapshot.buses.size()));
    for (const haylen::debug::Stats::Bus& bus : snapshot.buses) {
        lua_createtable(L, 0, 4);
        lua::Stack::push(L, bus.voices);
        lua_setfield(L, -2, "voices");
        lua::Stack::push(L, bus.playing);
        lua_setfield(L, -2, "playing");
        lua::Stack::push(L, bus.paused);
        lua_setfield(L, -2, "paused");
        lua::Stack::push(L, bus.processing);
        lua_setfield(L, -2, "processing");
        lua_setfield(L, -2, bus.name.c_str());
    }

    lua_setfield(L, -2, "buses");

    lua_createtable(L, 0, static_cast<int>(snapshot.objects.size()));
    for (const haylen::debug::ObjectCounter::Snapshot& object : snapshot.objects) {
        lua_createtable(L, 0, 5);
        lua_pushstring(L, object.kind == haylen::debug::ObjectCounter::Kind::Userdata ? "userdata" : "native");
        lua_setfield(L, -2, "kind");
        lua::Stack::push(L, object.created);
        lua_setfield(L, -2, "created");
        lua::Stack::push(L, object.alive);
        lua_setfield(L, -2, "alive");
        lua::Stack::push(L, object.destroyed);
        lua_setfield(L, -2, "destroyed");
        lua::Stack::push(L, object.bytes);
        lua_setfield(L, -2, "bytes");
        lua_setfield(L, -2, object.name.c_str());
    }

    lua_setfield(L, -2, "objects");
}

int DebugBinding::stats(lua_State* L) {
    pushStats(L, getPlugin(L).captureStats(lua::Runtime::getEngine(L)));
    return 1;
}

// Adds a monitor with `addMonitor(name, fn, {owner})`, where `fn` returns the number to show and runs once per frame, and returns its connection. An owner holds the function and removes the monitor when it ends.
int DebugBinding::addMonitor(lua_State* L) {
    std::string name = lua::Stack::read<std::string>(L, 1);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    const int owner = lua::Owners::pushOwner(L, lua::Options::find(L, 3, {kOwnerFields}));

    auto function = std::make_shared<lua::Owners::Function>(L, 2, owner);
    lua_State* main = lua::Runtime::getMainThread(L);
    // clang-format off
    haylen::core::Connection connection = getPlugin(L).addMonitor(std::move(name), [function, main]() -> std::optional<double> {
        if (!function->push(main)) {
            return std::nullopt;
        }

        lua::Runtime::protectedCall(main, 0, 1);
        int isNumber = 0;
        const lua_Number value = lua_tonumberx(main, -1, &isNumber);
        lua_pop(main, 1);

        if (isNumber == 0) {
            throw std::runtime_error("A debug monitor function returns a number.");
        }

        return static_cast<double>(value);
    });
    // clang-format on

    lua::Owners::pushConnection(L, owner, std::move(connection));
    return 1;
}

int DebugBinding::removeMonitor(lua_State* L) {
    lua::Stack::push(L, getPlugin(L).removeMonitor(lua::Stack::read<std::string_view>(L, 1)));
    return 1;
}

// Returns `{name, value, history}` for every monitor, with the history oldest first.
int DebugBinding::monitors(lua_State* L) {
    std::vector<std::shared_ptr<haylen::debug::Monitor>> all;
    getPlugin(L).readMonitors(all);
    std::vector<float> history;
    lua_createtable(L, static_cast<int>(all.size()), 0);
    for (std::size_t index = 0; index < all.size(); ++index) {
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, all[index]->getName());
        lua_setfield(L, -2, "name");
        lua::Stack::push(L, all[index]->getValue());
        lua_setfield(L, -2, "value");
        all[index]->readHistory(history);
        lua::Stack::push(L, history);
        lua_setfield(L, -2, "history");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int DebugBinding::setPassTiming(lua_State* L) {
    getPlugin(L).setPassTiming(lua::Stack::read<bool>(L, 1));
    return 0;
}

int DebugBinding::passTiming(lua_State* L) {
    lua::Stack::push(L, getPlugin(L).isPassTiming());
    return 1;
}

// Returns the last finished frame as `{milliseconds, average, fps, gpuMilliseconds, gpuPasses = {{name, milliseconds, compute}}, scopes = {{name, milliseconds, calls, depth}}}`.
int DebugBinding::frame(lua_State* L) {
    const haylen::debug::Profiler& profiler = lua::Runtime::getEngine(L).getProfiler();
    const double average = profiler.getAverageFrameMilliseconds();
    lua_createtable(L, 0, 4);
    lua::Stack::push(L, profiler.getLastFrameMilliseconds());
    lua_setfield(L, -2, "milliseconds");
    lua::Stack::push(L, average);
    lua_setfield(L, -2, "average");
    lua::Stack::push(L, profiler.getFramesPerSecond());
    lua_setfield(L, -2, "fps");

    if (const std::optional<gpu::Device::GpuFrameTime> gpu = lua::Runtime::getEngine(L).getGraphics().getGpuFrameTime()) {
        lua::Stack::push(L, gpu->seconds * 1000.0);
        lua_setfield(L, -2, "gpuMilliseconds");
    }

    if (const std::span<const gpu::Device::PassTime> passes = lua::Runtime::getEngine(L).getGraphics().getPassTimes(); !passes.empty()) {
        pushPasses(L, passes);
        lua_setfield(L, -2, "gpuPasses");
    }

    const std::span<const haylen::debug::ProfileSample> samples = profiler.getLastFrame();
    lua_createtable(L, static_cast<int>(samples.size()), 0);
    for (std::size_t index = 0; index < samples.size(); ++index) {
        const haylen::debug::ProfileSample& sample = samples[index];
        lua_createtable(L, 0, 4);
        lua::Stack::push(L, sample.name);
        lua_setfield(L, -2, "name");
        lua::Stack::push(L, sample.milliseconds);
        lua_setfield(L, -2, "milliseconds");
        lua::Stack::push(L, sample.calls);
        lua_setfield(L, -2, "calls");
        lua::Stack::push(L, sample.depth);
        lua_setfield(L, -2, "depth");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, "scopes");
    return 1;
}

void DebugBinding::pushPasses(lua_State* L, std::span<const gpu::Device::PassTime> passes) {
    lua_createtable(L, static_cast<int>(passes.size()), 0);
    for (std::size_t index = 0; index < passes.size(); ++index) {
        const gpu::Device::PassTime& pass = passes[index];
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, pass.label);
        lua_setfield(L, -2, "name");
        lua::Stack::push(L, pass.seconds * 1000.0);
        lua_setfield(L, -2, "milliseconds");
        lua::Stack::push(L, pass.compute);
        lua_setfield(L, -2, "compute");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

int DebugBinding::frameHistory(lua_State* L) {
    std::vector<float> history;
    lua::Runtime::getEngine(L).getProfiler().readFrameHistory(history);
    lua::Stack::push(L, history);
    return 1;
}

int DebugBinding::beginScope(lua_State* L) {
    lua::Runtime::getEngine(L).getProfiler().beginScriptScope(lua::Stack::read<std::string_view>(L, 1));
    return 0;
}

int DebugBinding::endScope(lua_State* L) {
    lua::Runtime::getEngine(L).getProfiler().endScriptScope();
    return 0;
}

// Runs `fn(...)` inside a profiler scope with `profile(name, fn, ...)` and returns what `fn` returns.
int DebugBinding::profile(lua_State* L) {
    const std::string name = lua::Stack::read<std::string>(L, 1);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    const haylen::debug::ProfileScope scope(lua::Runtime::getEngine(L).getProfiler(), name, haylen::debug::ProfileScope::Owner::Script);
    lua_call(L, lua_gettop(L) - 2, LUA_MULTRET);
    return lua_gettop(L) - 1;
}

// Returns up to `count` recent log lines, oldest first, as `{level, text}` tables.
int DebugBinding::recentLog(lua_State* L) {
    std::vector<haylen::debug::LogLine> lines;
    getPlugin(L).readRecentLog(lines);
    const std::size_t count = lua_isnoneornil(L, 1) ? lines.size() : lua::Stack::read<std::size_t>(L, 1);
    const std::size_t first = lines.size() > count ? lines.size() - count : 0;
    lua_createtable(L, static_cast<int>(lines.size() - first), 0);
    for (std::size_t index = first; index < lines.size(); ++index) {
        lua_createtable(L, 0, 2);
        lua::Stack::push(L, haylen::core::EnumNames<haylen::core::Log::Level>::name(lines[index].level));
        lua_setfield(L, -2, "level");
        lua::Stack::push(L, lines[index].message);
        lua_setfield(L, -2, "message");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index - first + 1));
    }

    return 1;
}

// Halts the app at the line that calls `breakpoint()` while a debugger is attached, and does nothing otherwise.
int DebugBinding::breakpoint(lua_State* L) {
    if (development::Debugger* debugger = development::Debugger::find(L)) {
        debugger->breakHere(L);
    }

    return 0;
}

int DebugBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"setStatsMode", &lua::Binding::native<&setStatsMode>}, {"statsMode", &lua::Binding::native<&statsMode>}, {"setStatsItem", &lua::Binding::native<&setStatsItem>}, {"statsItem", &lua::Binding::native<&statsItem>}, {"statsItems", &lua::Binding::native<&statsItems>}, {"setToggleKey", &lua::Binding::native<&setToggleKey>}, {"toggleKey", &lua::Binding::native<&toggleKey>}, {"setDrawing", &lua::Binding::native<&setDrawing>}, {"drawing", &lua::Binding::native<&drawing>}, {"drawings", &lua::Binding::native<&drawings>}, {"drawingNames", &lua::Binding::native<&drawingNames>}, {"setDrawKey", &lua::Binding::native<&setDrawKey>}, {"drawKey", &lua::Binding::native<&drawKey>}, {"addDrawer", &lua::Binding::native<&addDrawer>}, {"setObjectEvents", &lua::Binding::native<&setObjectEvents>}, {"objectEvents", &lua::Binding::native<&objectEvents>}, {"setPassTiming", &lua::Binding::native<&setPassTiming>}, {"passTiming", &lua::Binding::native<&passTiming>}, {"stats", &lua::Binding::native<&stats>}, {"addMonitor", &lua::Binding::native<&addMonitor>}, {"removeMonitor", &lua::Binding::native<&removeMonitor>}, {"monitors", &lua::Binding::native<&monitors>}, {"frame", &lua::Binding::native<&frame>}, {"frameHistory", &lua::Binding::native<&frameHistory>}, {"beginScope", &lua::Binding::native<&beginScope>}, {"endScope", &lua::Binding::native<&endScope>}, {"profile", &lua::Binding::native<&profile>}, {"recentLog", &lua::Binding::native<&recentLog>}, {"breakpoint", &lua::Binding::native<&breakpoint>}, {nullptr, nullptr},
    });
    DebugWindowBinding::install(L);
    lua::Binding::newModule(L, functions.data());
    ConsoleBinding::addFunctions(L);
    TraceBinding::addFunctions(L);
    GpuCaptureBinding::addFunctions(L);
    CrashBinding::addFunctions(L);
    InspectorBinding::addFunctions(L);
    TexturesBinding::addFunctions(L);
    DebugWindowBinding::addFunctions(L);
    return 1;
}

void DebugBinding::install(lua_State* L) {
    lua::Binding::preload(L, "haylen.debug", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::debug
