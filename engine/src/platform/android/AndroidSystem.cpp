#include "platform/android/AndroidSystem.hpp"

#include <string>
#include <utility>

#include "platform/android/AndroidDeviceInfo.hpp"

namespace haylen::platform {

AndroidSystem::AndroidSystem(std::shared_ptr<AndroidJni> value) : jni(std::move(value)) {
    const jclass system = jni->findClass("dev/haylen/HaylenSystem");
    infoMethod = jni->findMethod(system, "info", "()[B");
}

SystemInfo AndroidSystem::getInfo() {
    return AndroidDeviceInfo::toSystemInfo(jni->callText(infoMethod).value_or(std::string("{}")));
}

} // namespace haylen::platform
