#pragma once

#include <string_view>

namespace haylen::platform::android {

// The OpenGL ES version that the context of an Android app asks for, the newest one the device declares in the system property `ro.opengles.version`. Emulators create a context of exactly the version an app asks for, while every context reports the newest version of the device, so a GPU device would query the features of that version in a context without them. It compiles on every platform, so the tests of every host check it.
class GlesVersion final {
  public:
    int major = 3;
    int minor = 0;

    // Takes the value of `ro.opengles.version`, with the major version in its upper 16 bits and the minor version in its lower 16 bits.
    [[nodiscard]] static GlesVersion fromProperty(std::string_view value);

#if defined(__ANDROID__)
    // Devices that predate OpenGL ES 3 declare an older version, and an app still asks for 3.0 there.
    [[nodiscard]] static GlesVersion read();
#endif
};

} // namespace haylen::platform::android
