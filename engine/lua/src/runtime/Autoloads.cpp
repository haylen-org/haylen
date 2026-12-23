#include "runtime/Autoloads.hpp"

#include <lua.hpp>

#include <algorithm>
#include <cctype>
#include <exception>
#include <stdexcept>
#include <utility>

#include "core/ScriptedScene.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/lua/Runtime.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua {

std::string Autoloads::getName(std::string_view module) {
    const std::size_t dot = module.rfind('.');
    const std::string_view last = dot == std::string_view::npos ? module : module.substr(dot + 1);
    std::string name;
    bool upper = false;
    for (const char character : last) {
        if (character == '-' || character == '_') {
            upper = !name.empty();
            continue;
        }

        name.push_back(upper ? static_cast<char>(std::toupper(static_cast<unsigned char>(character))) : character);
        upper = false;
    }

    return name;
}

void Autoloads::pushList(lua_State* L) const {
    lua_createtable(L, static_cast<int>(entries.size()), 0);
    lua_Integer position = 0;
    for (const Entry& entry : entries) {
        if (!entry.stopped) {
            entry.table.push(L);
            lua_rawseti(L, -2, ++position);
        }
    }
}

void Autoloads::pushTable(lua_State* L) {
    if (lua_getfield(L, LUA_REGISTRYINDEX, kTable) == LUA_TTABLE) {
        return;
    }

    lua_pop(L, 1);
    lua_newtable(L);
    lua_pushvalue(L, -1);
    lua_setfield(L, LUA_REGISTRYINDEX, kTable);
}

void Autoloads::add(lua_State* L, const std::string& name, const std::string& module) {
    if (name.empty()) {
        throw std::invalid_argument("An autoload needs a name.");
    }

    // Adding the same module under the same name again keeps the autoload, so a module that adds one at its top level can run again when it reloads.
    for (const Entry& entry : entries) {
        if (entry.stopped) {
            continue;
        }

        if (entry.name == name && entry.module == module) {
            return;
        }

        if (entry.name == name) {
            throw std::invalid_argument("An autoload named \"" + name + "\" already exists.");
        }
    }

    // The module loads on the main thread in a protected call, so a failure shows the stack of the module that failed.
    lua_State* main = Runtime::getMainThread(L);
    const haylen::core::Engine::PhaseScope scope(Runtime::getEngine(main), haylen::core::Engine::Phase::Lifecycle);
    lua_getglobal(main, "require");
    lua_pushstring(main, module.c_str());
    Runtime::protectedCall(main, 1, 1);

    if (!lua_istable(main, -1)) {
        lua_pop(main, 1);
        throw std::invalid_argument("The autoload module \"" + module + "\" must return a table.");
    }

    // One table under two names would receive every callback twice.
    for (const Entry& entry : entries) {
        if (entry.stopped) {
            continue;
        }

        entry.table.push(main);
        const bool same = lua_rawequal(main, -1, -2) != 0;
        lua_pop(main, 1);

        if (same) {
            lua_pop(main, 1);
            throw std::invalid_argument("The module \"" + module + "\" is already the autoload \"" + entry.name + "\".");
        }
    }

    pushTable(main);
    lua_pushvalue(main, -2);
    lua_setfield(main, -2, name.c_str());
    lua_pop(main, 1);
    entries.push_back({.name = name, .module = module, .table = Reference(main, -1)});
    lua_pop(main, 1);

    // What `start` registers without an owner lives as long as the autoload, so the reload of a module whose top level adds the autoload, which keeps it and never starts it again, ends none of it.
    try {
        const Owners::DefaultScope unowned(main, 0);
        call(entries.back().table, "start");
    } catch (...) {
        release(takeOut(name));
        throw;
    }

    Runtime::getEngine(main).getEvents().emit(AutoloadStarted{.name = name});
}

void Autoloads::registerEvents(haylen::core::TypeRegistry& types) {
    types.add<AutoloadStarted>();
    types.add<AutoloadStopped>();
}

bool Autoloads::hasModule(std::string_view module) const noexcept {
    return std::ranges::any_of(entries, [module](const Entry& entry) { return !entry.stopped && entry.module == module; });
}

void Autoloads::call(const Reference& table, const char* method, int arguments, const std::function<void(lua_State*)>& pushArguments) {
    // clang-format off
    Runtime::protectedRun(table.getState(), [&](lua_State* L) {
        table.push(L);
        lua_getfield(L, -1, method);
        if (!lua_isfunction(L, -1)) {
            lua_pop(L, 2);
            return;
        }

        lua_insert(L, -2);

        if (pushArguments) {
            pushArguments(L);
        }

        lua_call(L, 1 + arguments, 0);
    });
    // clang-format on
}

bool Autoloads::canProcess(haylen::core::Engine& engine, const Entry& entry) {
    haylen::core::ProcessMode mode = haylen::core::ProcessMode::Inherit;
    // clang-format off
    Runtime::protectedRun(entry.table.getState(), [&](lua_State* L) {
        entry.table.push(L);
        mode = lua::core::ScriptedScene::readProcessMode(L, -1);
        lua_pop(L, 1);
    });
    // clang-format on
    return engine.getClock().canProcess(mode);
}

// Autoloads are visited by index, since a callback may add another autoload, and an entry is only read before its callback runs. A callback may stop an autoload too, which stays in the list as stopped until the next stage.
void Autoloads::fixedUpdate(haylen::core::Engine& engine, float stepSeconds) {
    compact();
    for (std::size_t index = 0; index < entries.size(); ++index) {
        if (!entries[index].stopped && canProcess(engine, entries[index])) {
            call(entries[index].table, "fixedUpdate", 1, [stepSeconds](lua_State* L) { lua_pushnumber(L, stepSeconds); });
        }
    }
}

void Autoloads::update(haylen::core::Engine& engine, float deltaSeconds) {
    compact();
    for (std::size_t index = 0; index < entries.size(); ++index) {
        if (!entries[index].stopped && canProcess(engine, entries[index])) {
            call(entries[index].table, "update", 1, [deltaSeconds](lua_State* L) { lua_pushnumber(L, deltaSeconds); });
        }
    }
}

void Autoloads::lateUpdate(haylen::core::Engine& engine, float deltaSeconds) {
    compact();
    for (std::size_t index = 0; index < entries.size(); ++index) {
        if (!entries[index].stopped && canProcess(engine, entries[index])) {
            call(entries[index].table, "lateUpdate", 1, [deltaSeconds](lua_State* L) { lua_pushnumber(L, deltaSeconds); });
        }
    }
}

void Autoloads::render() {
    compact();
    for (std::size_t index = 0; index < entries.size(); ++index) {
        if (!entries[index].stopped) {
            call(entries[index].table, "render");
        }
    }
}

void Autoloads::ui() {
    compact();
    for (std::size_t index = 0; index < entries.size(); ++index) {
        if (!entries[index].stopped) {
            call(entries[index].table, "ui");
        }
    }
}

void Autoloads::overlay() {
    compact();
    for (std::size_t index = 0; index < entries.size(); ++index) {
        if (!entries[index].stopped) {
            call(entries[index].table, "overlay");
        }
    }
}

void Autoloads::compact() {
    std::erase_if(entries, [](const Entry& entry) { return entry.stopped; });
}

Reference Autoloads::takeOut(std::string_view name) {
    const auto found = std::ranges::find_if(entries, [name](const Entry& entry) { return !entry.stopped && entry.name == name; });
    if (found == entries.end()) {
        return {};
    }

    found->stopped = true;
    lua_State* L = found->table.getState();
    pushTable(L);
    lua_pushnil(L);
    lua_setfield(L, -2, found->name.c_str());
    lua_pop(L, 1);
    return std::move(found->table);
}

// The table stays with the scripts that required the module, so what the autoload owns ends here and not with its table.
void Autoloads::release(const Reference& table) {
    if (!table.isValid()) {
        return;
    }

    // clang-format off
    Runtime::protectedRun(table.getState(), [&table](lua_State* L) {
        table.push(L);
        Owners::release(L, lua_gettop(L));
    });
    // clang-format on
}

// An autoload that fails to stop still lets go of what it owns and is told as stopped.
void Autoloads::remove(haylen::core::Engine& engine, std::string_view name) {
    const std::string removed(name);
    const Reference table = takeOut(removed);
    if (!table.isValid()) {
        return;
    }

    const haylen::core::Engine::PhaseScope scope(engine, haylen::core::Engine::Phase::Lifecycle);
    std::exception_ptr failure;
    try {
        call(table, "stop");
    } catch (...) {
        failure = std::current_exception();
    }

    release(table);
    engine.getEvents().emit(AutoloadStopped{.name = removed});
    if (failure) {
        std::rethrow_exception(failure);
    }
}

// Every autoload stops even when an earlier one fails, and the first failure is raised again at the end.
void Autoloads::stop(haylen::core::Engine& engine) {
    const haylen::core::Engine::PhaseScope scope(engine, haylen::core::Engine::Phase::Lifecycle);
    std::vector<Entry> stopping = std::exchange(entries, {});
    std::erase_if(stopping, [](const Entry& entry) { return entry.stopped; });
    std::exception_ptr failure;
    // clang-format off
    const auto attempt = [&failure](const auto& step) {
        try {
            step();
        } catch (...) {
            if (!failure) {
                failure = std::current_exception();
            }
        }
    };
    // clang-format on

    for (auto entry = stopping.rbegin(); entry != stopping.rend(); ++entry) {
        attempt([&entry] { call(entry->table, "stop"); });
        attempt([&engine, &entry] { engine.getEvents().emit(AutoloadStopped{.name = entry->name}); });
    }

    if (failure) {
        std::rethrow_exception(failure);
    }
}

} // namespace haylen::lua
