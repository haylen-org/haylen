#include "haylen/platform/plugins/NativePlugin.hpp"

#include "platform/PluginManifest.hpp"

namespace haylen::platform {

NativePlugin NativePlugin::read(const io::Package& package, std::string_view id, const core::Json& parameters) {
    const PluginManifest manifest = PluginManifest::read(package, id);
    NativePlugin plugin{.id = std::string(id), .version = manifest.getVersion(), .parameters = parameters};
    for (const auto& [name, value] : manifest.getDefaults().items()) {
        if (!plugin.parameters.contains(name)) {
            plugin.parameters[name] = value;
        }
    }

    return plugin;
}

std::vector<NativePlugin> NativePlugin::readAll(const io::Package& package, const std::map<std::string, core::AppConfig::Plugin>& plugins) {
    std::vector<NativePlugin> all;
    for (const auto& [id, entry] : plugins) {
        all.push_back(read(package, id, entry.parameters));
    }

    return all;
}

} // namespace haylen::platform
