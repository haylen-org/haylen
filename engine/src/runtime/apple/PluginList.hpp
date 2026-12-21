#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "platform/PluginScenes.hpp"

namespace haylen::platform::apple {

// The list `haylen-plugins.json` that the Apple backend writes at the root of the resources of an app: the plugins that bring a class or a scene for the platform of the app, in load order, with the values of their parameters. It lies outside the package, so the runtime reads it while the app launches without opening a protected release.
class PluginList final {
  public:
    struct Plugin {
        std::string id;
        std::optional<std::string> className;
        std::vector<PluginScenes::Declaration> scenes;
        core::Json parameters;
    };

    static constexpr std::string_view kFile = "haylen-plugins.json";

    // Reads the list of a folder, or none when the folder holds no list, as an executable that CMake builds, such as the desktop player. Throws `std::runtime_error` with a sentence that names the list when it cannot be read or is damaged.
    [[nodiscard]] static std::vector<Plugin> read(const std::filesystem::path& folder);

  private:
    [[nodiscard]] static Plugin readPlugin(const core::Json& entry);
};

} // namespace haylen::platform::apple
