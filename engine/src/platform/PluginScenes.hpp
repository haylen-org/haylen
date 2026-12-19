#pragma once

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace haylen::platform {

// The scenes that the plugins of an app run in roles of the system on the Apple platforms, such as the scene of the car display of CarPlay, by their roles. The engine runs the app in the scenes of its own roles, so no plugin takes one of them, and every other role belongs to one plugin.
class PluginScenes final {
  public:
    // What a plugin declares for a role: the role of the scene session, such as the role of the car display of CarPlay, with the Objective-C classes of the delegate of the plugin and of the scene of the system.
    struct Declaration {
        std::string role;
        std::string delegateClass;
        std::string sceneClass;
    };

    // A scene with the id of the plugin that declares it.
    struct Scene {
        std::string plugin;
        Declaration declared;
    };

    // The roles whose scenes the engine runs itself: the window of the app and the external displays of an iPhone or an iPad.
    static constexpr std::array<std::string_view, 2> kEngineRoles{"UIWindowSceneSessionRoleApplication", "UIWindowSceneSessionRoleExternalDisplayNonInteractive"};

    // Adds the scene of a plugin. Throws `std::runtime_error` when its role is one of the engine or another plugin declares the role already.
    void add(std::string_view plugin, const Declaration& scene);

    // The scene of a role, or nothing when no plugin declares the role.
    [[nodiscard]] const Scene* find(std::string_view role) const noexcept;

    [[nodiscard]] static bool isEngineRole(std::string_view role) noexcept;

  private:
    std::vector<Scene> scenes;
};

} // namespace haylen::platform
