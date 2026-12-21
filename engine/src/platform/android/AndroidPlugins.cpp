#include "platform/android/AndroidPlugins.hpp"

#include <optional>
#include <utility>

#include "haylen/core/Json.hpp"

namespace haylen::platform {

AndroidPlugins::AndroidPlugins(std::shared_ptr<AndroidJni> value) : jni(std::move(value)) {
    const jclass plugins = jni->findClass("dev/haylen/HaylenPlugins");
    reportErrorMethod = jni->findMethod(plugins, "reportError", "([B)V");
    const AndroidJni::Method idsMethod = jni->findMethod(plugins, "ids", "()[B");
    if (const std::optional<std::string> list = jni->callText(idsMethod)) {
        ids = core::Json::parse(*list).get<std::vector<std::string>>();
    }
}

void AndroidPlugins::reportError(std::string_view reportJson) {
    JNIEnv& env = jni->getEnv();
    const JavaLocalRef report = AndroidJni::toBytes(env, reportJson);
    jni->call(reportErrorMethod, {{.l = report.get()}});
}

} // namespace haylen::platform
