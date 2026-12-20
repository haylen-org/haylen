#include "platform/native/PluginLibraries.hpp"

#include <format>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <utility>

#include "haylen/core/Json.hpp"
#include "haylen/core/JsonValidator.hpp"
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

// The list is `{"plugins": [{"id", "library", "entry"}]}`, which the tooling writes into the build folder of the app, and a library without a folder of its own sits next to the list.
std::vector<PluginLibraries::Listed> PluginLibraries::read(const std::filesystem::path& list) {
    std::ifstream stream(list, std::ios::binary);
    if (!stream) {
        throw std::runtime_error(std::format("The player cannot read the list of plugins \"{}\". Run the app again with \"haylen app run\", which writes it.", list.generic_string()));
    }

    const std::string text{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    const std::string file = list.generic_string();
    const core::Json document = core::JsonValidator::parse(text, file);
    core::JsonValidator::requireKnownKeys(document, {"plugins"}, file);
    const auto plugins = document.find("plugins");
    if (plugins == document.end() || !plugins->is_array()) {
        throw std::runtime_error(std::format("The key \"plugins\" of \"{}\" must be a list of plugins. Run the app again with \"haylen app run\", which writes it.", file));
    }

    std::vector<Listed> listed;
    listed.reserve(plugins->size());
    for (const core::Json& plugin : *plugins) {
        core::JsonValidator::requireKnownKeys(plugin, {"id", "library", "entry"}, file);
        const std::filesystem::path library = readText(plugin, "library", file);
        listed.push_back({.id = readText(plugin, "id", file), .library = library.is_absolute() ? library : list.parent_path() / library, .entry = readText(plugin, "entry", file)});
    }

    return listed;
}

std::string PluginLibraries::readText(const core::Json& plugin, std::string_view key, std::string_view file) {
    const auto found = plugin.find(key);
    if (found == plugin.end() || !found->is_string() || found->get_ref<const std::string&>().empty()) {
        throw std::runtime_error(std::format("Every plugin of \"{}\" needs the text \"{}\". Run the app again with \"haylen app run\", which writes the list.", file, key));
    }

    return found->get<std::string>();
}

HaylenPluginEntry PluginLibraries::open(const Listed& plugin) {
    std::string failure;
    void* handle = LibraryLoader::load(plugin.library, failure);
    if (handle == nullptr) {
        throw std::runtime_error(std::format("The library \"{}\" of the plugin \"{}\" did not load: {}. Build the app again with \"haylen app run\".", plugin.library.generic_string(), plugin.id, failure));
    }

    void* entry = LibraryLoader::lookup(handle, plugin.entry);
    if (entry == nullptr) {
        throw std::runtime_error(std::format("The library \"{}\" of the plugin \"{}\" lacks its entry \"{}\". Define the entry of the plugin in the library with C linkage, as `docs/platform/plugins.md` shows.", plugin.library.generic_string(), plugin.id, plugin.entry));
    }

    return reinterpret_cast<HaylenPluginEntry>(entry);
}

} // namespace haylen::platform
