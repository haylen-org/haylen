#pragma once

#include <mutex>
#include <optional>

#include "haylen/platform/SystemFont.hpp"

namespace haylen::platform::linux {

// Finds the faces of the system that draw characters through fontconfig, which the engine loads at run time, so apps also run on systems without it, where they find no font of the system. The lookups use a configuration of fontconfig that the finder owns, never the implicit one of the process, so `release` frees everything fontconfig allocated for them. The fonts service and the end of the process hold it.
class Fonts final {
  public:
    [[nodiscard]] std::optional<SystemFont> find(char32_t codePoint);

    // Destroys the configuration, which the next lookup loads again. Fontconfig itself stays loaded while the process runs, since it keeps caches of the process that only its own end frees.
    void release() noexcept;

  private:
    // The functions of fontconfig the lookup calls, with its types as opaque pointers.
    struct Library {
        void* (*createConfig)() = nullptr;
        void (*destroyConfig)(void* config) = nullptr;
        void* (*createPattern)() = nullptr;
        void (*destroyPattern)(void* pattern) = nullptr;
        void* (*createCharSet)() = nullptr;
        void (*destroyCharSet)(void* set) = nullptr;
        int (*addChar)(void* set, unsigned int codePoint) = nullptr;
        int (*addCharSet)(void* pattern, const char* object, const void* set) = nullptr;
        int (*substitute)(void* config, void* pattern, int kind) = nullptr;
        void (*substituteDefaults)(void* pattern) = nullptr;
        void (*substituteConfigDefaults)(void* config, void* pattern) = nullptr;
        void* (*match)(void* config, void* pattern, int* result) = nullptr;
        int (*getString)(const void* pattern, const char* object, int index, unsigned char** value) = nullptr;
        int (*getInteger)(const void* pattern, const char* object, int index, int* value) = nullptr;
        int (*getCharSet)(const void* pattern, const char* object, int index, void** value) = nullptr;
        int (*hasChar)(const void* set, unsigned int codePoint) = nullptr;
    };

    // The values of `FcMatchPattern` and `FcResultMatch`.
    static constexpr int kMatchPattern = 0;
    static constexpr int kResultMatch = 0;

    // Loads fontconfig the first time and its configuration the first time after a release, and returns null on systems without it, with the lock held.
    [[nodiscard]] const Library* open();
    [[nodiscard]] static std::optional<Library> load();
    void fillDefaults(const Library& fontconfig, void* pattern) const;

    // The lookups run on the I/O pool, one at a time.
    std::mutex lock;
    bool loaded = false;
    std::optional<Library> library;
    void* config = nullptr;
};

} // namespace haylen::platform::linux
