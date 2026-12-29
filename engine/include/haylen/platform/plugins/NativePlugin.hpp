#pragma once

#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::io {
class Package;
}

namespace haylen::platform {

class PluginManifest;

// A plugin that `haylen.json` lists: a folder of the package with its `plugin.json` and its Lua modules, and a native part that each platform may provide. It is a distributable plugin of the app, not one of the engine plugins of `haylen::plugins`.
struct NativePlugin {
    std::string id;
    std::string version;

    // The parameter values of `haylen.json` over the defaults that `plugin.json` declares.
    core::Json parameters = core::Json::object();

    // The settings that `haylen.json` gives the plugin, an empty object without them.
    core::Json settings = core::Json::object();

    // Whether the native part of the plugin runs on this platform.
    bool native = false;

    // Reads the version and the parameter defaults of `plugins/<id>/plugin.json` in the package and applies the parameters and the settings of the entry that `haylen.json` gives the plugin. Throws `std::runtime_error` when the manifest is missing, is not JSON or has no contract or version.
    [[nodiscard]] static NativePlugin read(const io::Package& package, std::string_view id, const core::AppConfig::Plugin& entry);

    // Reads every plugin that `haylen.json` lists, as `read` does, each after the plugins that the `dependencies` of its `plugin.json` name and otherwise in the order of the ids. Throws `std::runtime_error` as `read` does, and for a dependency that `haylen.json` does not list and plugins that depend on one another.
    [[nodiscard]] static std::vector<NativePlugin> readAll(const io::Package& package, const std::map<std::string, core::AppConfig::Plugin>& plugins);

  private:
    [[nodiscard]] static NativePlugin fromManifest(const PluginManifest& manifest, std::string_view id, const core::AppConfig::Plugin& entry);
};

} // namespace haylen::platform
