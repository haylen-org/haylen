#pragma once

#include <filesystem>
#include <initializer_list>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "haylen/platform/native/NativeCallback.hpp"

namespace haylen::platform {

// Finds and loads the native libraries of an app and keeps them loaded for the rest of the process, because native code may still run from them after the app stops, and the callbacks of the app that native code may still call. The process keeps the one instance, and a library that the app links statically, as iOS apps do with static libraries, joins it with its symbols through `AppNativeLibraries::add` as the process starts, instead of being loaded.
class NativeLibraries final {
  public:
    NativeLibraries() = default;

    NativeLibraries(const NativeLibraries&) = delete;
    NativeLibraries& operator=(const NativeLibraries&) = delete;

    struct Symbol {
        const char* name = nullptr;
        void* address = nullptr;
    };

    // A library the process can call. The path, in UTF-8, is what Varn's `ffi.load` opens to reach the same loaded library, and a linked library has neither a path nor a handle, because its symbols are part of the app.
    struct Library {
        std::string name;
        std::string path{};
        void* handle = nullptr;
        bool linked = false;
    };

    // Whether the platform loads native libraries at run time, which a page and a port without the capability `dynamicLibraries` do not. Where it does not, only the libraries linked into the app load, by their names.
    [[nodiscard]] static bool isAvailable() noexcept;

    // Adds a folder that `open` searches before the folders of the platform, such as the one where the backend of the target `player` places the libraries of an app during development.
    void addSearchFolder(std::filesystem::path folder);

    // Adds a library linked into the app with the symbols it exposes, which replaces an earlier library of the name.
    void addLinked(std::string library, std::initializer_list<Symbol> symbols);

    // Loads a library from a path, or from a name looked up in the search folders, the folders of the platform and the linked libraries in that order. Throws `std::runtime_error` that lists every place it looked.
    [[nodiscard]] Library open(std::string_view name);

    // Returns the address of a symbol of the library, or null.
    [[nodiscard]] void* findSymbol(const Library& library, std::string_view name);

    // Returns the address of a symbol of the linked libraries, of the libraries loaded so far or of the app itself, or null.
    [[nodiscard]] void* findSymbol(std::string_view name);

    // A symbol of a library linked into the app, with the name of its library.
    struct LinkedSymbol {
        std::string library;
        std::string name;
        void* address = nullptr;
    };

    // Returns the symbols of the linked libraries, which a runtime of scripts finds by name without the app exporting them, such as `ffi.C` of Lua.
    [[nodiscard]] std::vector<LinkedSymbol> getLinkedSymbols();

    // Keeps a callback that native code may call until `releaseCallback`, even after the app that made it stopped, when its calls do nothing. Native code must not call a released callback, which ends with its last reference.
    void retainCallback(std::shared_ptr<NativeCallback> callback);
    void releaseCallback(const NativeCallback& callback);

    // Returns the file names a library of this name has on the platform, such as `libname.dylib` and `name.framework/name` on Apple platforms. A name with an extension is already a file name.
    [[nodiscard]] static std::vector<std::string> getFileNames(std::string_view name);

  private:
    // Finds a linked library on a platform that loads no library at run time.
    [[nodiscard]] Library openLinked(std::string_view name);

    std::mutex mutex;
    std::vector<std::filesystem::path> folders;
    std::unordered_map<std::string, std::unordered_map<std::string, void*>> linked;
    std::vector<Library> loaded;
    std::unordered_map<const NativeCallback*, std::shared_ptr<NativeCallback>> callbacks;
};

} // namespace haylen::platform
