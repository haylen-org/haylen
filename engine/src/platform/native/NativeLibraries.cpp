#include "haylen/platform/native/NativeLibraries.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "platform/native/LibraryLoader.hpp"

namespace haylen::platform {

bool NativeLibraries::isAvailable() noexcept {
    return LibraryLoader::isAvailable();
}

void NativeLibraries::addSearchFolder(std::filesystem::path folder) {
    const std::scoped_lock lock(mutex);
    if (std::ranges::find(folders, folder) == folders.end()) {
        folders.push_back(std::move(folder));
    }
}

void NativeLibraries::addLinked(std::string library, std::initializer_list<Symbol> symbols) {
    std::unordered_map<std::string, void*> table;
    for (const Symbol& symbol : symbols) {
        table.insert_or_assign(symbol.name, symbol.address);
    }

    const std::scoped_lock lock(mutex);
    linked.insert_or_assign(std::move(library), std::move(table));
}

std::vector<std::string> NativeLibraries::getFileNames(std::string_view name) {
    const std::string text(name);
    if (std::filesystem::path(text).has_extension()) {
        return {text};
    }

    return LibraryLoader::getFileNames(name);
}

NativeLibraries::Library NativeLibraries::open(std::string_view name) {
    if (name.empty()) {
        throw std::invalid_argument("A native library needs a name or a path.");
    }

    if (!LibraryLoader::isAvailable()) {
        return openLinked(name);
    }

    const std::scoped_lock lock(mutex);
    const std::filesystem::path given(name);
    std::vector<std::filesystem::path> candidates;
    if (given.has_parent_path()) {
        candidates.push_back(given);
    } else {
        std::vector<std::filesystem::path> places = folders;
        std::ranges::copy(LibraryLoader::getFolders(), std::back_inserter(places));

        for (const std::filesystem::path& folder : places) {
            for (const std::string& file : getFileNames(name)) {
                candidates.push_back(folder / file);
            }
        }
    }

    std::string searched;
    for (const std::filesystem::path& candidate : candidates) {
        const std::u8string text = candidate.u8string();
        const std::string path(text.begin(), text.end());
        if (const auto found = std::ranges::find(loaded, path, &Library::path); found != loaded.end()) {
            return *found;
        }

        std::string failure;
        if (void* handle = LibraryLoader::load(candidate, failure)) {
            Library library{.name = std::string(name), .path = path, .handle = handle};
            loaded.push_back(library);
            return library;
        }

        searched += "\n  " + path + ": " + failure;
    }

    if (!given.has_parent_path() && linked.contains(std::string(name))) {
        return {.name = std::string(name), .linked = true};
    }

    if (!given.has_parent_path()) {
        searched += "\n  The libraries linked into the app: none of this name";
    }

    throw std::runtime_error("The native library \"" + std::string(name) + "\" could not be loaded. These are the places it searched:" + searched + "\nPut the library in one of them or load it by its path.");
}

NativeLibraries::Library NativeLibraries::openLinked(std::string_view name) {
    const std::scoped_lock lock(mutex);
    if (linked.contains(std::string(name))) {
        return {.name = std::string(name), .linked = true};
    }

    throw std::runtime_error("This platform loads no native library at run time, so the library \"" + std::string(name) + "\" loads only when the app links it, which it does not. Where the platform links native libraries, list it in the \"native\" section of \"haylen.json\" with \"link\": \"static\" and the symbols that Lua calls. A web page links none, so a web app reaches JavaScript through \"haylen.bridge\" instead.");
}

void* NativeLibraries::findSymbol(const Library& library, std::string_view name) {
    if (!library.linked) {
        return LibraryLoader::lookup(library.handle, std::string(name));
    }

    const std::scoped_lock lock(mutex);
    const auto table = linked.find(library.name);
    if (table == linked.end()) {
        return nullptr;
    }

    const auto symbol = table->second.find(std::string(name));
    return symbol != table->second.end() ? symbol->second : nullptr;
}

void* NativeLibraries::findSymbol(std::string_view name) {
    const std::string text(name);
    const std::scoped_lock lock(mutex);
    for (const auto& [library, table] : linked) {
        if (const auto symbol = table.find(text); symbol != table.end()) {
            return symbol->second;
        }
    }

    for (const Library& library : loaded) {
        if (void* address = LibraryLoader::lookup(library.handle, text)) {
            return address;
        }
    }

    return LibraryLoader::lookupProcess(text);
}

std::vector<NativeLibraries::LinkedSymbol> NativeLibraries::getLinkedSymbols() {
    const std::scoped_lock lock(mutex);
    std::vector<LinkedSymbol> symbols;
    for (const auto& [library, table] : linked) {
        for (const auto& [symbol, address] : table) {
            symbols.push_back({.library = library, .name = symbol, .address = address});
        }
    }

    return symbols;
}

void NativeLibraries::retainCallback(std::shared_ptr<NativeCallback> callback) {
    const NativeCallback* key = callback.get();
    const std::scoped_lock lock(mutex);
    callbacks.insert_or_assign(key, std::move(callback));
}

void NativeLibraries::releaseCallback(const NativeCallback& callback) {
    const std::scoped_lock lock(mutex);
    callbacks.erase(&callback);
}

} // namespace haylen::platform
