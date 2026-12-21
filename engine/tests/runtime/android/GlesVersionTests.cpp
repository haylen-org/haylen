#include <gtest/gtest.h>

#include "runtime/android/GlesVersion.hpp"

namespace haylen::platform::android {

TEST(AndroidGlesVersionTest, AsksForTheNewestVersionTheDeviceDeclares) {
    // An emulator that declares OpenGL ES 3.1 reports 3.1 in a context of 3.0 as well, so the context asks for 3.1.
    const GlesVersion emulator = GlesVersion::fromProperty("196609");
    EXPECT_EQ(emulator.major, 3);
    EXPECT_EQ(emulator.minor, 1);

    const GlesVersion newest = GlesVersion::fromProperty("196610");
    EXPECT_EQ(newest.major, 3);
    EXPECT_EQ(newest.minor, 2);
    EXPECT_EQ(GlesVersion::fromProperty("196608").minor, 0);
}

} // namespace haylen::platform::android
