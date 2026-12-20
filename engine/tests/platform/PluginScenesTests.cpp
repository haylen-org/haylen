#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <string_view>

#include "platform/PluginScenes.hpp"

namespace haylen::platform {

TEST(PluginScenesTest, FindsTheSceneOfEachDeclaredRole) {
    PluginScenes scenes;
    scenes.add("car", {.role = "CPTemplateApplicationSceneSessionRoleApplication", .delegateClass = "CarSceneDelegate", .sceneClass = "CPTemplateApplicationScene"});
    scenes.add("cluster", {.role = "CPTemplateApplicationInstrumentClusterSceneSessionRoleApplication", .delegateClass = "ClusterSceneDelegate", .sceneClass = "CPTemplateApplicationInstrumentClusterScene"});

    const PluginScenes::Scene* car = scenes.find("CPTemplateApplicationSceneSessionRoleApplication");
    ASSERT_NE(car, nullptr);
    EXPECT_EQ(car->plugin, "car");
    EXPECT_EQ(car->declared.delegateClass, "CarSceneDelegate");
    EXPECT_EQ(car->declared.sceneClass, "CPTemplateApplicationScene");

    const PluginScenes::Scene* cluster = scenes.find("CPTemplateApplicationInstrumentClusterSceneSessionRoleApplication");
    ASSERT_NE(cluster, nullptr);
    EXPECT_EQ(cluster->plugin, "cluster");
    EXPECT_EQ(scenes.find("UIWindowSceneSessionRoleVolumetricApplication"), nullptr);
}

TEST(PluginScenesTest, RefusesTheRolesOfTheEngine) {
    PluginScenes scenes;
    for (const std::string_view role : PluginScenes::kEngineRoles) {
        try {
            scenes.add("car", {.role = std::string(role), .delegateClass = "CarSceneDelegate", .sceneClass = "UIWindowScene"});
            FAIL() << "The role " << role << " of the engine went to a plugin.";
        } catch (const std::runtime_error& error) {
            EXPECT_EQ(std::string(error.what()), "The plugin \"car\" declares a scene of the role \"" + std::string(role) + "\", which the engine runs itself, so its scene does not run. Remove the \"apple.scene\" contribution of that role from its \"plugin.json\".");
        }

        EXPECT_EQ(scenes.find(role), nullptr);
    }
}

TEST(PluginScenesTest, RefusesASecondPluginOfOneRole) {
    PluginScenes scenes;
    scenes.add("car", {.role = "CPTemplateApplicationSceneSessionRoleApplication", .delegateClass = "CarSceneDelegate", .sceneClass = "CPTemplateApplicationScene"});

    try {
        scenes.add("maps", {.role = "CPTemplateApplicationSceneSessionRoleApplication", .delegateClass = "MapsSceneDelegate", .sceneClass = "CPTemplateApplicationScene"});
        FAIL() << "A second plugin took the role of the car display.";
    } catch (const std::runtime_error& error) {
        EXPECT_EQ(std::string(error.what()), "The plugins \"car\" and \"maps\" both declare a scene of the role \"CPTemplateApplicationSceneSessionRoleApplication\", so only the scene of \"car\" runs. Keep one of them in the app.");
    }

    const PluginScenes::Scene* kept = scenes.find("CPTemplateApplicationSceneSessionRoleApplication");
    ASSERT_NE(kept, nullptr);
    EXPECT_EQ(kept->plugin, "car");
}

} // namespace haylen::platform
