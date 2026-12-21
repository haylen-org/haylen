#include "modules/LogModule.hpp"

#include "core/LogBinding.hpp"
#include "core/LogSinks.hpp"

namespace haylen::lua::modules {

LogModule::LogModule() : sinks(std::make_unique<core::LogSinks>()) {}

LogModule::~LogModule() = default;

void LogModule::install(haylen::core::Engine&, lua_State* L) {
    lua::core::LogBinding::install(L);
}

// The sinks hold Lua functions, so they leave the log while the Lua state is still open.
void LogModule::stop(haylen::core::Engine&) {
    sinks->clear();
}

core::LogSinks& LogModule::getSinks() noexcept {
    return *sinks;
}

} // namespace haylen::lua::modules
