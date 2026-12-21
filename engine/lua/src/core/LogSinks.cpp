#include "core/LogSinks.hpp"

#include <lua.hpp>

#include <algorithm>
#include <utility>

#include "haylen/core/JobSystem.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::core {

LogSinks::~LogSinks() {
    clear();
}

// Sinks whose connection or owner ended leave the list whenever another joins it.
haylen::core::Connection LogSinks::add(std::shared_ptr<const lua::Owners::Function> function, haylen::core::Log::Level level, haylen::core::Lifetime owner, haylen::core::JobSystem& jobs, lua_State* L) {
    std::erase_if(sinks, [](const std::shared_ptr<Sink>& sink) { return !sink->isConnected(); });
    auto sink = std::make_shared<Sink>(Sink::Settings{.function = std::move(function), .level = level, .owner = owner, .jobs = &jobs, .state = L});
    sink->attach();
    sinks.push_back(sink);
    return haylen::core::Connection(sink);
}

void LogSinks::clear() noexcept {
    for (const std::shared_ptr<Sink>& sink : sinks) {
        sink->disconnect();
    }

    sinks.clear();
}

// The log calls a listener only between `addListener` and `removeListener`, so the sink that `disconnect` takes out is never called again.
void LogSinks::Sink::attach() {
    listener = haylen::core::Log::addListener([this](haylen::core::Log::Level line, std::string_view message) { receive(line, message); });
}

void LogSinks::Sink::disconnect() {
    if (const std::optional<std::uint64_t> held = std::exchange(listener, std::nullopt)) {
        haylen::core::Log::removeListener(*held);
    }
}

// The log holds its own lock while it calls the sink, so the sink only keeps the line and posts one delivery until that delivery runs.
void LogSinks::Sink::receive(haylen::core::Log::Level line, std::string_view message) {
    if (line < settings.level) {
        return;
    }

    {
        const std::scoped_lock lock(mutex);
        pending.push_back({.level = line, .message = std::string(message)});
        if (std::exchange(posted, true)) {
            return;
        }
    }

    // clang-format off
    settings.jobs->postToFrame([held = weak_from_this()] {
        if (const std::shared_ptr<Sink> sink = held.lock()) {
            sink->deliver();
        }
    }, settings.owner);
    // clang-format on
}

void LogSinks::Sink::deliver() {
    delivering.clear();
    {
        const std::scoped_lock lock(mutex);
        std::swap(delivering, pending);
        posted = false;
    }

    if (!isConnected() || blocked || delivering.empty()) {
        return;
    }

    lua_State* L = settings.state;
    if (!settings.function->push(L)) {
        return;
    }

    lua_createtable(L, static_cast<int>(delivering.size()), 0);
    for (std::size_t index = 0; index < delivering.size(); ++index) {
        lua_createtable(L, 0, 2);
        lua::Stack::push(L, delivering[index].level);
        lua_setfield(L, -2, "level");
        lua::Stack::push(L, delivering[index].message);
        lua_setfield(L, -2, "message");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua::Runtime::protectedCall(L, 1, 0);
}

} // namespace haylen::lua::core
