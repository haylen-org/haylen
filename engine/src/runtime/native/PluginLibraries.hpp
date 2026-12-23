#pragma once

#include <deque>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/AppPlugins.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::platform {

// The libraries of the plugins of the contract that a player of the SDK loads for the app it plays, which the file of `--plugins` lists, each with the id of its plugin, its file relative to the folder of the list, the name of its entry, its scope, the services of the process that `haylen.json` chooses it for and the values of its parameters. A library stays loaded for the rest of the process, since the definition and the services of its plugin point into it.
class PluginLibraries final {
  public:
    // Loads every library of the list and finds the entry of each one. Throws `std::runtime_error` with a sentence that names the list, or the plugin and its file, when the list cannot be read, the platform loads no libraries, a library does not load or it lacks its entry.
    void load(const std::filesystem::path& list);

    [[nodiscard]] std::span<const core::AppPlugins::Entry> getEntries() const noexcept {
        return entries;
    }

  private:
    struct Listed {
        std::string id;
        std::filesystem::path library{};
        std::string entry;
        core::PluginDefinition::Scope scope = core::PluginDefinition::Scope::Engine;
        std::vector<std::string> chooses;
        std::string parameters;
    };

    [[nodiscard]] static std::vector<Listed> read(const std::filesystem::path& list);
    [[nodiscard]] static std::vector<Listed> readList(const core::JsonReader& document, const std::filesystem::path& folder);
    [[nodiscard]] static std::string readNonEmpty(const core::JsonReader& value);
    [[nodiscard]] static HaylenPluginEntry open(const Listed& plugin);

    // The ids, the names of the chosen services and the parameters live in deques, whose elements never move, so the entries keep pointing at them.
    std::deque<std::string> names;
    std::deque<std::vector<std::string_view>> choices;
    std::vector<core::AppPlugins::Entry> entries;
};

} // namespace haylen::platform
