#pragma once

struct lua_State;

namespace haylen::lua::core {

// Installs the class `haylen.Cancellation` and `haylen.newCancellation`, which makes one for the option `cancel` of asynchronous calls.
class CancellationBinding final {
  public:
    static void install(lua_State* L);
    static int newCancellation(lua_State* L);

  private:
    static int cancel(lua_State* L);
    static int isCancelled(lua_State* L);
};

} // namespace haylen::lua::core
