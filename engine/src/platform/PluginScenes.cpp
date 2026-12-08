#include "platform/PluginScenes.hpp"

#include <algorithm>
#include <stdexcept>

namespace haylen::platform {

void PluginScenes::add(std::string_view plugin, const PluginManifest::AppleScene& scene) {
    if (isEngineRole(scene.role)) {
        throw std::runtime_error("The plugin \"" + std::string(plugin) + "\" declares a scene of the role \"" + scene.role + "\", which the engine runs itself, so its scene does not run. Remove the \"appleScene\" contribution of that role from its \"plugin.json\".");
    }

    if (const Scene* earlier = find(scene.role)) {
        throw std::runtime_error("The plugins \"" + earlier->plugin + "\" and \"" + std::string(plugin) + "\" both declare a scene of the role \"" + scene.role + "\", so only the scene of \"" + earlier->plugin + "\" runs. Keep one of them in the app.");
    }

    scenes.push_back({.plugin = std::string(plugin), .declared = scene});
}

const PluginScenes::Scene* PluginScenes::find(std::string_view role) const noexcept {
    const auto found = std::ranges::find(scenes, role, [](const Scene& scene) -> std::string_view { return scene.declared.role; });
    return found == scenes.end() ? nullptr : &*found;
}

bool PluginScenes::isEngineRole(std::string_view role) noexcept {
    return std::ranges::find(kEngineRoles, role) != kEngineRoles.end();
}

} // namespace haylen::platform
