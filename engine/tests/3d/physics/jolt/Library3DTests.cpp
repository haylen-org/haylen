#include <gtest/gtest.h>

#include <Jolt/Jolt.h>

#include "3d/physics/jolt/Library3D.hpp"

namespace haylen::physics3d::jolt {

// A check of Jolt that fails is a bug of the engine, which the log names with its place before the process ends, so a debugger, a crash reporter and a fuzzer see it.
TEST(Library3DTest, ReportsAFailedCheckOfJoltAsAnInternalErrorWithItsPlace) {
    GTEST_FLAG_SET(death_test_style, "threadsafe");
    EXPECT_DEATH(Library3D::failCheck("count > 0", "The list is empty", "Jolt/Physics/Body.cpp", 12), "Haylen hit an internal error in its 3D physics, where the check \"count > 0\" failed at Jolt/Physics/Body.cpp:12: The list is empty");
    EXPECT_DEATH(Library3D::failCheck("count > 0", nullptr, "Jolt/Physics/Body.cpp", 12), "failed at Jolt/Physics/Body.cpp:12. Report it");
}

// The builds where Jolt checks its own rules hand every failed check to the report instead of a trap that says nothing.
TEST(Library3DTest, HandsTheFailedChecksOfJoltToTheReport) {
    GTEST_FLAG_SET(death_test_style, "threadsafe");
    Library3D::initialize();
    JPH_IF_ENABLE_ASSERTS(EXPECT_DEATH(JPH_ASSERT(false, "The check fails."), "Haylen hit an internal error in its 3D physics, where the check \"false\" failed at .*: The check fails."));
}

} // namespace haylen::physics3d::jolt
