#pragma once

#include <vector>

#include "haylen/platform/License.hpp"
#include "haylen/platform/System.hpp"

struct lua_State;

namespace haylen::lua::platform {

// Installs `haylen.system`, which tells what the device is, its theme, its battery, its power saving mode, its time zone and the languages the person prefers, reads and writes the clipboard and reads the licenses of what the app ships.
class SystemBinding final {
  public:
    static void install(lua_State* L);

  private:
    static void pushLanguagesChanged(lua_State* L, const haylen::platform::System::SystemLanguagesChanged& event);

    static void pushLicenses(lua_State* L, const std::vector<haylen::platform::License>& licenses);

    static int info(lua_State* L);
    static int theme(lua_State* L);
    static int battery(lua_State* L);
    static int powerSaving(lua_State* L);
    static int thermalState(lua_State* L);
    static int timeZone(lua_State* L);
    static int languages(lua_State* L);
    static int readClipboard(lua_State* L);
    static int writeClipboard(lua_State* L);
    static int licenses(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::platform
