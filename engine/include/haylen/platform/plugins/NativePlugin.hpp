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

// A plugin that `haylen.json` lists: a folder of the package with its `plugin.json` and its Lua modules, and a native part that each platform may provide. It is a distributable plugin of the app, not one of the engine plugins of `haylen::plugins`.
struct NativePlugin {
    std::string id;
    std::string version;

    // The parameter values of `haylen.json` over the defaults that `plugin.json` declares.
    core::Json parameters = core::Json::object();

    // Whether the native part of the plugin runs on this platform.
    bool native = false;

    // Reads the version and the parameter defaults of `plugins/<id>/plugin.json` in the package and applies the `parameters` that `haylen.json` gives the plugin over them. Throws `std::runtime_error` when the manifest is missing, is not JSON or has no contract or version.
    [[nodiscard]] static NativePlugin read(const io::Package& package, std::string_view id, const core::Json& parameters);

    // Reads every plugin that `haylen.json` lists, as `read` does, in the order of its ids. Throws `std::runtime_error` as `read` does.
    [[nodiscard]] static std::vector<NativePlugin> readAll(const io::Package& package, const std::map<std::string, core::AppConfig::Plugin>& plugins);
};

} // namespace haylen::platform
