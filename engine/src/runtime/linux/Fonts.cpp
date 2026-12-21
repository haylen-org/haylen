#include "runtime/linux/Fonts.hpp"

#include <dlfcn.h>

#include <string>

#include "runtime/linux/Glib.hpp"

namespace haylen::platform::linux {

// The pattern asks for the character alone, so fontconfig fills in the languages of the person and the family of the system and picks the face that draws it best, and the face counts only when its character set holds the character.
std::optional<SystemFont> Fonts::find(char32_t codePoint) {
    const std::scoped_lock guard(lock);
    const Library* fontconfig = open();
    if (fontconfig == nullptr) {
        return std::nullopt;
    }

    void* pattern = fontconfig->createPattern();
    void* characters = fontconfig->createCharSet();
    fontconfig->addChar(characters, codePoint);
    fontconfig->addCharSet(pattern, "charset", characters);
    fontconfig->destroyCharSet(characters);
    fontconfig->substitute(config, pattern, kMatchPattern);
    fillDefaults(*fontconfig, pattern);

    int result = 0;
    void* matched = fontconfig->match(config, pattern, &result);
    fontconfig->destroyPattern(pattern);
    if (matched == nullptr) {
        return std::nullopt;
    }

    unsigned char* file = nullptr;
    int face = 0;
    void* covered = nullptr;
    const bool named = fontconfig->getString(matched, "file", 0, &file) == kResultMatch;
    const bool listed = fontconfig->getCharSet(matched, "charset", 0, &covered) == kResultMatch;
    std::optional<SystemFont> font;
    if (named && listed && fontconfig->hasChar(covered, codePoint) != 0) {
        fontconfig->getInteger(matched, "index", 0, &face);
        const std::string path(reinterpret_cast<const char*>(file));
        font = SystemFont{.name = path + "#" + std::to_string(face), .file = path, .face = face};
    }

    fontconfig->destroyPattern(matched);
    return font;
}

void Fonts::release() noexcept {
    const std::scoped_lock guard(lock);
    if (config != nullptr) {
        library->destroyConfig(config);
        config = nullptr;
    }
}

const Fonts::Library* Fonts::open() {
    if (!loaded) {
        library = load();
        loaded = true;
    }

    if (!library) {
        return nullptr;
    }

    if (config == nullptr) {
        config = library->createConfig();
    }

    return config != nullptr ? &*library : nullptr;
}

std::optional<Fonts::Library> Fonts::load() {
    void* handle = dlopen("libfontconfig.so.1", RTLD_NOW | RTLD_LOCAL);
    if (handle == nullptr) {
        return std::nullopt;
    }

    Library loading;
    bool complete = true;
    complete = Glib::find(handle, loading.createConfig, "FcInitLoadConfigAndFonts") && complete;
    complete = Glib::find(handle, loading.destroyConfig, "FcConfigDestroy") && complete;
    complete = Glib::find(handle, loading.createPattern, "FcPatternCreate") && complete;
    complete = Glib::find(handle, loading.destroyPattern, "FcPatternDestroy") && complete;
    complete = Glib::find(handle, loading.createCharSet, "FcCharSetCreate") && complete;
    complete = Glib::find(handle, loading.destroyCharSet, "FcCharSetDestroy") && complete;
    complete = Glib::find(handle, loading.addChar, "FcCharSetAddChar") && complete;
    complete = Glib::find(handle, loading.addCharSet, "FcPatternAddCharSet") && complete;
    complete = Glib::find(handle, loading.substitute, "FcConfigSubstitute") && complete;
    complete = Glib::find(handle, loading.substituteDefaults, "FcDefaultSubstitute") && complete;
    complete = Glib::find(handle, loading.match, "FcFontMatch") && complete;
    complete = Glib::find(handle, loading.getString, "FcPatternGetString") && complete;
    complete = Glib::find(handle, loading.getInteger, "FcPatternGetInteger") && complete;
    complete = Glib::find(handle, loading.getCharSet, "FcPatternGetCharSet") && complete;
    complete = Glib::find(handle, loading.hasChar, "FcCharSetHasChar") && complete;
    if (!complete) {
        dlclose(handle);
        return std::nullopt;
    }

    // Fontconfig adds this function in the version whose default substitution reads a configuration, so earlier versions lack it and read none there.
    Glib::find(handle, loading.substituteConfigDefaults, "FcConfigSetDefaultSubstitute");
    return loading;
}

// The default substitution of recent versions of fontconfig reads a configuration, and without one it loads the implicit configuration of the process, which nothing frees, so the lookup hands it its own.
void Fonts::fillDefaults(const Library& fontconfig, void* pattern) const {
    if (fontconfig.substituteConfigDefaults != nullptr) {
        fontconfig.substituteConfigDefaults(config, pattern);
        return;
    }

    fontconfig.substituteDefaults(pattern);
}

} // namespace haylen::platform::linux
