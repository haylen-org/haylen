#pragma once

#include "haylen/platform/native/NativeLibraries.hpp"

namespace haylen::platform {

// The native libraries that the executable of an app links in statically, whose symbols Lua reaches by name without the app exporting them. The executable defines `add` once, as it defines `core::AppPlugins::getEntries`, and the process calls it once as it starts: the generated project of an app adds the libraries that it links with `NativeLibraries::addLinked`, and the players of the SDK add none.
class AppNativeLibraries final {
  public:
    // Defined by the executable, not by the engine.
    static void add(NativeLibraries& libraries);
};

} // namespace haylen::platform
