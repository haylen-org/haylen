#pragma once

#include <dlfcn.h>

namespace haylen::platform {

// GLib, GObject and GIO of the desktop, which the engine loads at run time through GIO, whose dependencies bring the other two, so apps also run on systems without them. The engine runs the main context of GLib once per frame without blocking, where the signals of GLib reach the frame thread, such as the changes of the settings portal and those of the toolkits that native libraries use on the frame thread.
class LinuxGlib final {
  public:
    // Loads GIO the first time and returns its handle, which is null on systems without it.
    [[nodiscard]] static void* open();

    // Sets the function to the symbol that a library or one of its dependencies defines, and returns whether the symbol exists.
    template <typename Function> static bool find(void* handle, Function& function, const char* name) {
        function = reinterpret_cast<Function>(dlsym(handle, name));
        return function != nullptr;
    }

    // Dispatches what is ready in the main context without waiting, once GIO is loaded.
    static void iterate();

  private:
    // GIO with the function that runs its main context, which stays loaded for the process, since the objects of GLib that the services hold live as long.
    struct Library {
        void* handle = nullptr;
        bool opened = false;
        int (*iterateContext)(void* context, int mayBlock) = nullptr;
    };

    static Library& library;
};

} // namespace haylen::platform
