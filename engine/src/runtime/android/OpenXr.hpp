#pragma once

#include <jni.h>
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>

#include <memory>
#include <utility>

#include "runtime/android/Jni.hpp"
#include "runtime/android/Runtime.hpp"
#include "runtime/openxr/Instance.hpp"

namespace haylen::platform::android {

// What the OpenXR runtime of Android needs of the process: the loader of OpenXR starts with the virtual machine and the activity of the app, and the instance names them too, through `XR_KHR_loader_init_android` and `XR_KHR_android_create_instance`. The activity is the one that shows the app when the instance starts, on the frame thread. It reads through `HaylenOpenXr` whether Android XR started the app as a panel, as its manifest declares.
class OpenXr final {
  public:
    OpenXr(JavaVM& value, std::shared_ptr<Jni> calls, std::shared_ptr<const Runtime> owner);

    // The platform of the instance of OpenXR, whose functions keep this object.
    [[nodiscard]] static openxr::Instance::Platform makePlatform(const std::shared_ptr<OpenXr>& openXr);

  private:
    void initializeLoader() const;
    [[nodiscard]] const void* describe();
    [[nodiscard]] jobject findActivity() const;
    [[nodiscard]] bool startsAsPanel() const;

    JavaVM& vm;
    std::shared_ptr<Jni> jni;
    std::shared_ptr<const Runtime> runtime;
    Jni::Method panelMethod;
    XrInstanceCreateInfoAndroidKHR info{.type = XR_TYPE_INSTANCE_CREATE_INFO_ANDROID_KHR, .next = nullptr, .applicationVM = nullptr, .applicationActivity = nullptr};
};

} // namespace haylen::platform::android
