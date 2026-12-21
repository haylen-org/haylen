#include "platform/native/PluginLibraries.hpp"

#include <format>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <utility>

#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "platform/native/LibraryLoader.hpp"

namespace haylen::platform {

void PluginLibraries::load(const std::filesystem::path& list) {
    if (!LibraryLoader::isAvailable()) {
        throw std::runtime_error(std::format("The player cannot load the plugins of \"{}\", since this platform loads no libraries while an app runs.", list.generic_string()));
    }

    for (const Listed& plugin : read(list)) {
        const HaylenPluginEntry entry = open(plugin);
        const std::string& id = ids.emplace_back(plugin.id);
        entries.push_back({.id = id, .entry = entry});
    }
}

// The list is `{"plugins": [{"id", "library", "entry"}]}`, which the tooling writes into the build folder of the app, and a library without a folder of its own sits next to the list. A list that breaks this form is outdated or damaged, so its error says how to write it again.
std::vector<PluginLibraries::Listed> PluginLibraries::read(const std::filesystem::path& list) {
    std::ifstream stream(list, std::ios::binary);
    if (!stream) {
        throw std::runtime_error(std::format("The player cannot read the list of plugins \"{}\". Run the app again with \"haylen app run\", which writes it.", list.generic_string()));
    }

    const std::string text{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    const std::string file = list.generic_string();
    try {
        const core::Json document = core::JsonReader::parse(text, file);
        return readList(core::JsonReader(document, file), list.parent_path());
    } catch (const std::invalid_argument& error) {
        throw std::runtime_error(std::string(error.what()) + " Run the app again with \"haylen app run\", which writes the list again.");
    }
}

std::vector<PluginLibraries::Listed> PluginLibraries::readList(const core::JsonReader& document, const std::filesystem::path& folder) {
    const core::JsonReader plugins = document.requireObject({"plugins"}).at("plugins").requireList();
    std::vector<Listed> listed;
    listed.reserve(plugins.size());
    for (std::size_t index = 0; index < plugins.size(); ++index) {
        const core::JsonReader plugin = plugins.item(index).requireObject({"id", "library", "entry"});
        const std::filesystem::path library = readNonEmpty(plugin.at("library"));
        listed.push_back({.id = readNonEmpty(plugin.at("id")), .library = library.is_absolute() ? library : folder / library, .entry = readNonEmpty(plugin.at("entry"))});
    }

    return listed;
}

std::string PluginLibraries::readNonEmpty(const core::JsonReader& value) {
    std::string name = value.readText();
    if (name.empty()) {
        value.fail("a text that is not empty");
    }

    return name;
}

HaylenPluginEntry PluginLibraries::open(const Listed& plugin) {
    std::string failure;
    void* handle = LibraryLoader::load(plugin.library, failure);
    if (handle == nullptr) {
        throw std::runtime_error(std::format("The library \"{}\" of the plugin \"{}\" did not load: {}. Build the app again with \"haylen app run\", or package the plugin again with \"haylen plugin package\" for this version of Haylen.", plugin.library.generic_string(), plugin.id, failure));
    }

    void* entry = LibraryLoader::lookup(handle, plugin.entry);
    if (entry == nullptr) {
        throw std::runtime_error(std::format("The library \"{}\" of the plugin \"{}\" lacks its entry \"{}\". Define the entry of the plugin in the library with C linkage, as `docs/platform/plugins.md` shows.", plugin.library.generic_string(), plugin.id, plugin.entry));
    }

    return reinterpret_cast<HaylenPluginEntry>(entry);
}

} // namespace haylen::platform
