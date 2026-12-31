#include <dlfcn.h>

#include <cstdio>

namespace web_side_module {

// Loads the side module as the dynamic runtime loads the engine part of a plugin, and prints what it answers.
class Main {
  public:
    using Entry = int (*)(int);

    static int run() {
        void* library = dlopen("/part.so", RTLD_NOW);
        void* entry = library != nullptr ? dlsym(library, "haylen_side_module_part") : nullptr;
        if (entry == nullptr) {
            std::printf("The side module did not load. %s\n", dlerror());
            return 1;
        }

        std::printf("The side module answered %d.\n", reinterpret_cast<Entry>(entry)(40));
        return 0;
    }
};

} // namespace web_side_module

int main() {
    return web_side_module::Main::run();
}
