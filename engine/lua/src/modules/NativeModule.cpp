#include "modules/NativeModule.hpp"

#include <memory>
#include <stdexcept>

#include "haylen/core/Engine.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/platform/PlatformPlugin.hpp"
#include "haylen/platform/native/NativeLibraries.hpp"
#include "platform/native/NativeBinding.hpp"
#include "platform/native/NativeCallbacks.hpp"
#include "varn/runtime/Runtime.h"

namespace haylen::lua::modules {

// The symbols of the linked libraries reach `ffi.C` by name, so the app need not export them.
void NativeModule::install(haylen::core::Engine& engine, lua_State* L) {
    varn::runtime::Runtime& runtime = engine.getService<ScriptPlugin>().getRuntime();
    haylen::platform::NativeLibraries& libraries = engine.getService<haylen::platform::PlatformPlugin>().getNativeLibraries();
    for (const haylen::platform::NativeLibraries::LinkedSymbol& symbol : libraries.getLinkedSymbols()) {
        if (!runtime.addSymbol(symbol.name, symbol.address)) {
            throw std::runtime_error("The symbol \"" + symbol.name + "\" of the linked library \"" + symbol.library + "\" has another address in another linked library. Add each symbol with one address.");
        }
    }

    callbacks = std::make_shared<lua::platform::NativeCallbacks>(L);
    lua::platform::NativeBinding::install(L);
}

void NativeModule::stop(haylen::core::Engine&) {
    callbacks.reset();
}

} // namespace haylen::lua::modules
