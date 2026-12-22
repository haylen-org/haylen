#include "runtime/android/OpenXr.hpp"

#include <stdexcept>
#include <utility>

#include "gpu/openxr/Results.hpp"

namespace haylen::platform::android {

OpenXr::OpenXr(JavaVM& value, std::shared_ptr<Jni> calls, std::shared_ptr<const Runtime> owner) : vm(value), jni(std::move(calls)), runtime(std::move(owner)) {
    panelMethod = jni->findMethod(jni->findClass("dev/haylen/HaylenOpenXr"), "startsAsPanel", "()Z");
}

openxr::Instance::Platform OpenXr::makePlatform(const std::shared_ptr<OpenXr>& openXr) {
    return {
        .extensions = {XR_KHR_ANDROID_CREATE_INSTANCE_EXTENSION_NAME},
        .initializeLoader = [openXr] { openXr->initializeLoader(); },
        .describe = [openXr] { return openXr->describe(); },
        .startsAsPanel = [openXr] { return openXr->startsAsPanel(); },
    };
}

void OpenXr::initializeLoader() const {
    PFN_xrInitializeLoaderKHR initialize = nullptr;
    gpu::openxr::Results::check(xrGetInstanceProcAddr(XR_NULL_HANDLE, "xrInitializeLoaderKHR", reinterpret_cast<PFN_xrVoidFunction*>(&initialize)), "start its loader");
    const XrLoaderInitInfoAndroidKHR loader{.type = XR_TYPE_LOADER_INIT_INFO_ANDROID_KHR, .next = nullptr, .applicationVM = &vm, .applicationContext = findActivity()};
    gpu::openxr::Results::check(initialize(reinterpret_cast<const XrLoaderInitInfoBaseHeaderKHR*>(&loader)), "start its loader");
}

const void* OpenXr::describe() {
    info = {.type = XR_TYPE_INSTANCE_CREATE_INFO_ANDROID_KHR, .next = nullptr, .applicationVM = &vm, .applicationActivity = findActivity()};
    return &info;
}

bool OpenXr::startsAsPanel() const {
    return jni->callBoolean(panelMethod).value_or(false);
}

jobject OpenXr::findActivity() const {
    const jobject activity = runtime->getJavaActivity();
    if (activity == nullptr) {
        throw std::runtime_error("The OpenXR runtime of Android starts only while an activity shows the app.");
    }

    return activity;
}

} // namespace haylen::platform::android
