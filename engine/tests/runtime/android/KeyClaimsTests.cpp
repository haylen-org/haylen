#include <gtest/gtest.h>

#include "runtime/android/KeyClaims.hpp"

namespace haylen::platform::android {

using Action = KeyClaims::Action;

TEST(AndroidKeyClaimsTest, ThePressDecidesForItsRepeatsAndItsRelease) {
    KeyClaims claims;
    EXPECT_TRUE(claims.take(29, Action::Press, true));
    EXPECT_TRUE(claims.take(29, Action::Repeat, false));
    EXPECT_TRUE(claims.take(29, Action::Release, false));

    // A press that went to a view, such as a focused text field, keeps its release from the app.
    EXPECT_FALSE(claims.take(29, Action::Press, false));
    EXPECT_FALSE(claims.take(29, Action::Repeat, true));
    EXPECT_FALSE(claims.take(29, Action::Release, true));
}

TEST(AndroidKeyClaimsTest, AReleaseWithoutAPressGoesToTheViews) {
    KeyClaims claims;
    EXPECT_TRUE(claims.take(62, Action::Press, true));
    EXPECT_TRUE(claims.take(62, Action::Release, true));
    EXPECT_FALSE(claims.take(62, Action::Release, true));
}

TEST(AndroidKeyClaimsTest, KeyCodesOutsideTheRangeOfAndroidGoToTheViews) {
    KeyClaims claims;
    EXPECT_FALSE(claims.take(-1, Action::Press, true));
    EXPECT_FALSE(claims.take(KeyClaims::kKeyCodes, Action::Press, true));
}

} // namespace haylen::platform::android
