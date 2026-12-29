#include "haylen/platform/plugins/NativePlugin.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

#include "platform/PluginManifest.hpp"

namespace haylen::platform {

NativePlugin NativePlugin::read(const io::Package& package, std::string_view id, const core::AppConfig::Plugin& entry) {
    return fromManifest(PluginManifest::read(package, id), id, entry);
}

// A plugin waits until every plugin it depends on is placed, and plugins that wait on one another could never load.
std::vector<NativePlugin> NativePlugin::readAll(const io::Package& package, const std::map<std::string, core::AppConfig::Plugin>& plugins) {
    std::vector<std::pair<NativePlugin, std::vector<std::string>>> waiting;
    for (const auto& [id, entry] : plugins) {
        const PluginManifest manifest = PluginManifest::read(package, id);
        for (const std::string& dependency : manifest.getDependencies()) {
            if (!plugins.contains(dependency)) {
                throw std::runtime_error(std::format("The plugin \"{}\" depends on the plugin \"{}\", which \"plugins\" of \"haylen.json\" does not list. Add the plugin \"{}\" to the app.", id, dependency, dependency));
            }
        }

        waiting.emplace_back(fromManifest(manifest, id, entry), manifest.getDependencies());
    }

    std::vector<NativePlugin> all;
    while (!waiting.empty()) {
        // clang-format off
        const auto ready = std::ranges::find_if(waiting, [&all](const std::pair<NativePlugin, std::vector<std::string>>& plugin) {
            return std::ranges::all_of(plugin.second, [&all](const std::string& dependency) { return std::ranges::find(all, dependency, &NativePlugin::id) != all.end(); });
        });
        // clang-format on

        if (ready == waiting.end()) {
            std::string listed;
            for (std::size_t index = 0; index < waiting.size(); ++index) {
                listed += std::format("{}\"{}\"", index == 0 ? "" : index + 1 == waiting.size() ? " and " : ", ", waiting[index].first.id);
            }

            throw std::runtime_error(std::format("The plugins {} depend on one another through the \"dependencies\" of their \"plugin.json\", so none of them can start first. Remove one of them from the \"dependencies\" of another.", listed));
        }

        all.push_back(std::move(ready->first));
        waiting.erase(ready);
    }

    return all;
}

NativePlugin NativePlugin::fromManifest(const PluginManifest& manifest, std::string_view id, const core::AppConfig::Plugin& entry) {
    NativePlugin plugin{.id = std::string(id), .version = manifest.getVersion(), .parameters = entry.parameters};
    if (!entry.settings.is_null()) {
        plugin.settings = entry.settings;
    }

    for (const auto& [name, value] : manifest.getDefaults().items()) {
        if (!plugin.parameters.contains(name)) {
            plugin.parameters[name] = value;
        }
    }

    return plugin;
}

} // namespace haylen::platform
