#pragma once

#include "haylen/debug/Breadcrumb.hpp"
#include "haylen/plugins/DebugPlugin.hpp"

struct lua_State;

namespace haylen::lua::debug {

// Adds the breadcrumbs and the report of the last native crash to `haylen.debug`.
class CrashBinding final {
  public:
    static void addFunctions(lua_State* L);

  private:
    static void pushBreadcrumb(lua_State* L, const haylen::debug::Breadcrumb& breadcrumb);
    static void pushBreadcrumbAdded(lua_State* L, const haylen::plugins::DebugPlugin::BreadcrumbAdded& event);

    static int addBreadcrumb(lua_State* L);
    static int breadcrumbs(lua_State* L);
    static int lastCrash(lua_State* L);
};

} // namespace haylen::lua::debug
