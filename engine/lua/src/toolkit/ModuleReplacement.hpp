#pragma once

struct lua_State;

namespace haylen::lua {

// Puts the loaders of replacements in the place of the modules that Lua state holds, one over the other. The loader of a replacement calls the function of the replacement with the name of the module and the function `inner`, which returns the module that the replacement stands in front of: the value that scripts required before, or the one that the loader under it returns, built at the first call.
class ModuleReplacement final {
  public:
    ModuleReplacement() = delete;

    // Takes the function of a replacement from the top of the stack and leaves its loader there with the function `inner` above it, which stands for what the module holds now.
    static void push(lua_State* L, const char* name);

    // Takes a loader, or nil for none, from the top of the stack, gives it to the module and drops the value that scripts required, so the next `require` calls it.
    static void setLoader(lua_State* L, const char* name);

    // Takes the function `inner` of a replacement that leaves from the top of the stack and gives the module back the loader and the value that it stands for.
    static void restore(lua_State* L, const char* name);

    // Takes a loader and, above it, the function `inner` that the loader hands its replacement from now on.
    static void setInner(lua_State* L);

    // Takes a function `inner` from the top of the stack and drops the value that it built, since a replacement under it left.
    static void dropValue(lua_State* L);

  private:
    static int load(lua_State* L);
    static int openInner(lua_State* L);
};

} // namespace haylen::lua
