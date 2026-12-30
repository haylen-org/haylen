#include <gtest/gtest.h>

#include <string>

#include "runtime/android/DeviceInfo.hpp"

namespace haylen::platform::android {

TEST(AndroidDeviceInfoTest, ReadsWhatTheJavaSideTells) {
    const SystemInfo info = DeviceInfo::toSystemInfo(R"({"osVersion": "16", "deviceModel": "Phone 9", "manufacturer": "Maker", "cpuName": "Chip G4", "cpuCores": 8, "memoryBytes": 12884901888, "scrollFriction": 0.012, "touchSlop": 8.0, "minimumFlingSpeed": 50.0, "maximumFlingSpeed": 8000.0, "television": false, "tablet": false})");
    EXPECT_EQ(info.os, SystemInfo::Os::Android);
    EXPECT_EQ(info.deviceKind, SystemInfo::DeviceKind::Phone);
    EXPECT_EQ(info.osVersion, "16");
    EXPECT_EQ(info.deviceModel, "Phone 9");
    EXPECT_EQ(info.manufacturer, "Maker");
    EXPECT_EQ(info.cpuName, "Chip G4");
    EXPECT_EQ(info.cpuCores, 8);
    EXPECT_EQ(info.memoryBytes, 12884901888U);
    EXPECT_FLOAT_EQ(info.scrollFriction, 0.012F);
    EXPECT_FLOAT_EQ(info.touchSlop, 8.0F);
    EXPECT_FLOAT_EQ(info.minimumFlingSpeed, 50.0F);
    EXPECT_FLOAT_EQ(info.maximumFlingSpeed, 8000.0F);
    EXPECT_FLOAT_EQ(info.touchTarget, 48.0F);
}

TEST(AndroidDeviceInfoTest, TellsTheKindOfDeviceAndLeavesTheRestUnknown) {
    EXPECT_EQ(DeviceInfo::toSystemInfo(R"({"tablet": true})").deviceKind, SystemInfo::DeviceKind::Tablet);
    EXPECT_EQ(DeviceInfo::toSystemInfo(R"({"television": true, "tablet": true})").deviceKind, SystemInfo::DeviceKind::Tv);
    EXPECT_EQ(DeviceInfo::toSystemInfo(R"({"watch": true})").deviceKind, SystemInfo::DeviceKind::Watch);
    EXPECT_EQ(DeviceInfo::toSystemInfo(R"({"car": true, "tablet": true})").deviceKind, SystemInfo::DeviceKind::Car);
    EXPECT_EQ(DeviceInfo::toSystemInfo(R"({"headset": true, "tablet": true})").deviceKind, SystemInfo::DeviceKind::Headset);

    // The processor has no name before Android 12, and Java reports nothing when it fails.
    const SystemInfo empty = DeviceInfo::toSystemInfo("{}");
    EXPECT_EQ(empty.deviceKind, SystemInfo::DeviceKind::Phone);
    EXPECT_TRUE(empty.cpuName.empty());
    EXPECT_EQ(empty.memoryBytes, 0U);
    const core::Json json = empty.toJson();
    EXPECT_EQ(json.size(), 5U);
    EXPECT_EQ(json["deviceKind"], "phone");
    EXPECT_EQ(json["os"], "android");
    EXPECT_EQ(json["touchTarget"], 48.0F);
}

// A maker may set a number that no list works with, which counts as none, so the engine goes on with its own.
TEST(AndroidDeviceInfoTest, LeavesOutTheNumbersOfAMakerThatNoListWorksWith) {
    const SystemInfo info = DeviceInfo::toSystemInfo(R"({"scrollFriction": 0, "touchSlop": 500, "minimumFlingSpeed": -50, "maximumFlingSpeed": 8000})");
    EXPECT_EQ(info.scrollFriction, 0.0F);
    EXPECT_EQ(info.touchSlop, 0.0F);
    EXPECT_EQ(info.minimumFlingSpeed, 0.0F);
    EXPECT_EQ(info.maximumFlingSpeed, 8000.0F);
}

} // namespace haylen::platform::android
