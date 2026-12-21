#include "platform/native/LibraryLoader.hpp"

#include <dlfcn.h>

#include <system_error>

namespace haylen::platform {

bool LibraryLoader::isAvailable() noexcept {
    return true;
}

// The preload plugin of Emscripten compiles the files whose names end in `.so` while the page loads them, so the dynamic runtime opens a side module without compiling it on the thread of the page.
std::vector<std::string> LibraryLoader::getFileNames(std::string_view name) {
    return {"lib" + std::string(name) + ".so"};
}

// The page preloads the side modules of the engine parts of plugins into this folder, whose list `--plugins` names.
std::vector<std::filesystem::path> LibraryLoader::getFolders() {
    return {std::filesystem::path("/haylen-plugins")};
}

void* LibraryLoader::load(const std::filesystem::path& file, std::string& failure) {
    std::error_code error;
    if (!std::filesystem::exists(file, error)) {
        failure = "not found";
        return nullptr;
    }

    void* handle = dlopen(file.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (handle == nullptr) {
        const char* text = dlerror();
        failure = text != nullptr ? text : "dlopen failed";
    }

    return handle;
}

void* LibraryLoader::lookup(void* handle, const std::string& name) {
    return dlsym(handle, name.c_str());
}

void* LibraryLoader::lookupProcess(const std::string& name) {
    return dlsym(RTLD_DEFAULT, name.c_str());
}

} // namespace haylen::platform
