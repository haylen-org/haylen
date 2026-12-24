#include "development/DebuggerPlugin.hpp"

#include "development/Debugger.hpp"
#include "development/Development.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/platform/DevelopmentSession.hpp"

namespace haylen::lua::development {

void DebuggerPlugin::define(haylen::core::PluginDefinition& definition) {
    definition.setId("haylen.lua.debugger");
    definition.setName("Lua debugger");
    definition.provide(*this);
    definition.hook<&DebuggerPlugin::beginFrame>(haylen::core::Stages::kPreUpdate);
    definition.hook<&DebuggerPlugin::endFrame>(haylen::core::Stages::kEndFrame);
}

// The script plugin starts before the debugger, so the debugger follows the Lua state from before the code of the app runs.
void DebuggerPlugin::start(haylen::core::Engine& engine) {
    session = engine.getDevelopmentSession();
    if (session != nullptr) {
        lua::development::Development::of(*session).getDebugger().attach(engine.getService<lua::ScriptPlugin>().getState());
    }
}

void DebuggerPlugin::beginFrame(haylen::core::Engine& engine, const haylen::core::Plugin::StageContext&) {
    if (session != nullptr) {
        lua::development::Development::of(*session).getDebugger().update(engine.getService<lua::ScriptPlugin>().getState());
    }
}

void DebuggerPlugin::endFrame(haylen::core::Engine&, const haylen::core::Plugin::StageContext&) {
    if (session != nullptr) {
        lua::development::Development::of(*session).getDebugger().endFrame();
    }
}

void DebuggerPlugin::stop(haylen::core::Engine&) {
    if (session != nullptr) {
        lua::development::Development::of(*session).getDebugger().detach();
    }
}

} // namespace haylen::lua::development
