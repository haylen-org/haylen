#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"

namespace haylen::core {
class PluginSet;
}

namespace haylen::io {
class Package;
}

namespace haylen::platform {

// The parts of the `plugin.json` of a plugin in the package that the runtime reads: the version, the plugins it depends on, the defaults of its parameters and the names of the sections of `haylen.json` that it reads. The tooling checks the whole file against its schema, and the runtime checks again what it reads and that the file names the version of the plugin contract it was written for, since the player also runs package folders that the tooling never saw.
class PluginManifest final {
  public:
    // Reads `plugins/<id>/plugin.json` of the package. Throws `std::runtime_error` when the manifest is missing, is not a JSON object, has no contract or version, or holds a field that the runtime reads in a form other than the one of the schema.
    [[nodiscard]] static PluginManifest read(const io::Package& package, std::string_view id);

    [[nodiscard]] const std::string& getVersion() const noexcept;

    // The ids of the plugins that `dependencies` names, in alphabetical order.
    [[nodiscard]] const std::vector<std::string>& getDependencies() const noexcept;

    // The defaults of the parameters that declare one, by name.
    [[nodiscard]] const core::Json& getDefaults() const noexcept;

    // The names of the sections of `haylen.json` that `sections` declares, which the plugin reads.
    [[nodiscard]] const std::vector<std::string>& getSections() const noexcept;

    // The names of the sections of `haylen.json` that the plugins of an app read: the sections that the definitions of its plugin set read and the sections that the `plugin.json` of every plugin that `haylen.json` of the package lists declares, which a plugin without a part that runs in the engine reads too, such as one whose Lua module reads its section.
    [[nodiscard]] static std::vector<std::string> readConfigSections(const core::PluginSet& plugins, const io::Package& package);

  private:
    std::string version;
    std::vector<std::string> dependencies;
    core::Json defaults = core::Json::object();
    std::vector<std::string> sections;

    static void checkContract(const core::Json& manifest, const std::string& path);
    [[nodiscard]] static std::vector<std::string> readDependencies(const core::Json& manifest, const std::string& path);
    [[nodiscard]] static core::Json readDefaults(const core::Json& manifest, const std::string& path);
    [[nodiscard]] static std::vector<std::string> readSectionNames(const core::Json& manifest, const std::string& path);
};

} // namespace haylen::platform
