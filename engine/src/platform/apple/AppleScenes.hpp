#pragma once

#include <TargetConditionals.h>

#if !TARGET_OS_OSX
#import <UIKit/UIKit.h>

#include <string_view>
#include <vector>

#include "platform/PluginManifest.hpp"
#include "platform/PluginScenes.hpp"

namespace haylen::platform {

// The scenes of roles of the system that the plugins of the app declare with their `appleScene` contributions, such as the scene of the car display of CarPlay, which UIKit connects with the delegate and the scene classes of the plugin.
class AppleScenes final {
  public:
    // Adds the scenes that a loaded plugin declares for this destination. A scene of a role that the engine or another plugin owns, or whose classes the app lacks, is logged with the reason and does not run.
    static void add(std::string_view plugin, const std::vector<PluginManifest::AppleScene>& declared);

    // The configuration of a scene of a role that a plugin declares, named after the plugin as the scene manifest of the `Info.plist` names it, or nil when no plugin declares the role.
    [[nodiscard]] static UISceneConfiguration* _Nullable configure(UISceneSessionRole _Nonnull role);

  private:
    // Whether the app holds the classes of a scene, which logs what it lacks.
    [[nodiscard]] static bool hasClasses(std::string_view plugin, const PluginManifest::AppleScene& scene);

    static PluginScenes scenes;
};

} // namespace haylen::platform
#endif
