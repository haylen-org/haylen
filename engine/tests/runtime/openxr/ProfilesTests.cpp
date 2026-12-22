#include <gtest/gtest.h>

#include <set>
#include <string>
#include <utility>

#include "runtime/openxr/Profiles.hpp"

namespace haylen::platform::openxr {

TEST(OpenXrProfilesTest, EveryProfileBindsActionsOfTheSetOnceInEachHand) {
    for (const Profiles::Profile& profile : Profiles::kProfiles) {
        EXPECT_TRUE(profile.path.starts_with("/interaction_profiles/")) << profile.path;
        std::set<std::pair<std::string, bool>> bound;
        for (const Profiles::Binding& binding : profile.bindings) {
            EXPECT_LT(Profiles::findAction(binding.action), Profiles::kActions.size()) << profile.name << " binds " << binding.action;
            EXPECT_TRUE(binding.left || binding.right) << profile.name << " binds " << binding.action << " in no hand";
            if (binding.left) {
                EXPECT_TRUE(bound.emplace(std::string(binding.action), true).second) << profile.name << " binds " << binding.action << " twice in the left hand";
            }

            if (binding.right) {
                EXPECT_TRUE(bound.emplace(std::string(binding.action), false).second) << profile.name << " binds " << binding.action << " twice in the right hand";
            }
        }

        // Every source of input has its ray, its grip, its trigger and its motor in both hands.
        for (const std::string_view action : {Profiles::kAim, Profiles::kGrip, Profiles::kTrigger, Profiles::kHaptic}) {
            EXPECT_TRUE(bound.contains({std::string(action), true}) && bound.contains({std::string(action), false})) << profile.name << " lacks " << action;
        }
    }
}

TEST(OpenXrProfilesTest, NamesAProfileByItsControllersAndKeepsThePathOfAnUnknownOne) {
    EXPECT_EQ(Profiles::findName("/interaction_profiles/oculus/touch_controller"), "oculus-touch");
    EXPECT_EQ(Profiles::findName("/interaction_profiles/vendor/pen"), "/interaction_profiles/vendor/pen");
    EXPECT_EQ(Profiles::findAction("not-an-action"), Profiles::kActions.size());
}

} // namespace haylen::platform::openxr
