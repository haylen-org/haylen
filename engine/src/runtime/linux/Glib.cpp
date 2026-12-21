#include "runtime/linux/Glib.hpp"

namespace haylen::platform::linux {

void* Glib::open() {
    if (opened) {
        return handle;
    }

    opened = true;
    void* loaded = dlopen("libgio-2.0.so.0", RTLD_NOW | RTLD_LOCAL);
    if (loaded != nullptr && find(loaded, iterateContext, "g_main_context_iteration")) {
        handle = loaded;
    }

    return handle;
}

void Glib::iterate() {
    if (iterateContext != nullptr) {
        iterateContext(nullptr, 0);
    }
}

} // namespace haylen::platform::linux
