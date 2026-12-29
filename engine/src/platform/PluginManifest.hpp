#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"

namespace haylen::io {
class Package;
}

namespace haylen::platform {

// The parts of the `plugin.json` of a plugin in the package that the runtime reads: the version, the plugins it depends on and the defaults of its parameters. The tooling checks the whole file against its schema, and the runtime checks again what it reads and that the file names the version of the plugin contract it was written for, since the player also runs package folders that the tooling never saw.
class PluginManifest final {
  public:
    // Reads `plugins/<id>/plugin.json` of the package. Throws `std::runtime_error` when the manifest is missing, is not a JSON object, has no contract or version, or holds a field that the runtime reads in a form other than the one of the schema.
    [[nodiscard]] static PluginManifest read(const io::Package& package, std::string_view id);

    [[nodiscard]] const std::string& getVersion() const noexcept;

    // The ids of the plugins that `dependencies` names, in alphabetical order.
    [[nodiscard]] const std::vector<std::string>& getDependencies() const noexcept;

    // The defaults of the parameters that declare one, by name.
    [[nodiscard]] const core::Json& getDefaults() const noexcept;

  private:
    std::string version;
    std::vector<std::string> dependencies;
    core::Json defaults = core::Json::object();

    static void checkContract(const core::Json& manifest, const std::string& path);
    [[nodiscard]] static std::vector<std::string> readDependencies(const core::Json& manifest, const std::string& path);
    [[nodiscard]] static core::Json readDefaults(const core::Json& manifest, const std::string& path);
};

} // namespace haylen::platform
