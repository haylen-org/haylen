#include "runtime/android/System.hpp"

#include <string>
#include <utility>

#include "runtime/android/DeviceInfo.hpp"

namespace haylen::platform::android {

System::System(std::shared_ptr<Jni> value) : jni(std::move(value)) {
    const jclass system = jni->findClass("dev/haylen/HaylenSystem");
    infoMethod = jni->findMethod(system, "info", "()[B");
}

SystemInfo System::getInfo() {
    return DeviceInfo::toSystemInfo(jni->callText(infoMethod).value_or(std::string("{}")));
}

} // namespace haylen::platform::android
