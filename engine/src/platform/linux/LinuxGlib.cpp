#include "platform/linux/LinuxGlib.hpp"

namespace haylen::platform {

LinuxGlib::Library& LinuxGlib::library = *new Library();

void* LinuxGlib::open() {
    if (library.opened) {
        return library.handle;
    }

    library.opened = true;
    void* loaded = dlopen("libgio-2.0.so.0", RTLD_NOW | RTLD_LOCAL);
    if (loaded != nullptr && find(loaded, library.iterateContext, "g_main_context_iteration")) {
        library.handle = loaded;
    }

    return library.handle;
}

void LinuxGlib::iterate() {
    if (library.iterateContext != nullptr) {
        library.iterateContext(nullptr, 0);
    }
}

} // namespace haylen::platform
