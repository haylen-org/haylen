#import "runtime/apple/Scenes.hpp"

#if !TARGET_OS_OSX
#include <exception>

#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Log.hpp"

namespace haylen::platform::apple {

void Scenes::add(std::string_view plugin, const std::vector<PluginScenes::Declaration>& declared) {
    for (const PluginScenes::Declaration& scene : declared) {
        if (!hasClasses(plugin, scene)) {
            continue;
        }

        try {
            scenes.add(plugin, scene);
        } catch (const std::exception& error) {
            core::Log::error("{}", haylen::core::ExceptionText::describe(error));
        }
    }
}

UISceneConfiguration* Scenes::configure(UISceneSessionRole role) {
    const PluginScenes::Scene* scene = scenes.find(role.UTF8String);
    if (scene == nullptr) {
        return nil;
    }

    UISceneConfiguration* configuration = [[UISceneConfiguration alloc] initWithName:@(scene->plugin.c_str()) sessionRole:role];
    configuration.delegateClass = NSClassFromString(@(scene->declared.delegateClass.c_str()));
    configuration.sceneClass = NSClassFromString(@(scene->declared.sceneClass.c_str()));
    return configuration;
}

bool Scenes::hasClasses(std::string_view plugin, const PluginScenes::Declaration& scene) {
    const char* delegateName = scene.delegateClass.c_str();
    Class delegate = NSClassFromString(@(delegateName));
    if (delegate == nil || ![delegate conformsToProtocol:@protocol(UISceneDelegate)]) {
        core::Log::error("The scene of the role \"{}\" of the plugin \"{}\" does not run, because the app holds no class \"{}\" that conforms to \"UISceneDelegate\". The \"sources\" of the Apple part of the plugin do not define it, or a Swift class of them names itself without \"@objc({})\".", scene.role, plugin, delegateName, delegateName);
        return false;
    }

    const char* sceneName = scene.sceneClass.c_str();
    Class type = NSClassFromString(@(sceneName));
    if (type == nil || ![type isSubclassOfClass:UIScene.class]) {
        core::Log::error("The scene of the role \"{}\" of the plugin \"{}\" does not run, because \"{}\" is no scene class of the system that the app links, such as \"CPTemplateApplicationScene\" of the \"CarPlay.framework\" that the plugin adds with an \"apple.framework\" contribution.", scene.role, plugin, sceneName);
        return false;
    }

    return true;
}

} // namespace haylen::platform::apple
#endif
