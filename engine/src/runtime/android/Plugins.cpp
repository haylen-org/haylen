#include "runtime/android/Plugins.hpp"

#include <optional>
#include <utility>

#include "haylen/core/Json.hpp"

namespace haylen::platform::android {

Plugins::Plugins(std::shared_ptr<Jni> value) : jni(std::move(value)) {
    const jclass plugins = jni->findClass("dev/haylen/HaylenPlugins");
    reportErrorMethod = jni->findMethod(plugins, "reportError", "([B)V");
    stopMethod = jni->findMethod(plugins, "stop", "()V");
    const Jni::Method idsMethod = jni->findMethod(plugins, "ids", "()[B");
    if (const std::optional<std::string> list = jni->callText(idsMethod)) {
        ids = core::Json::parse(*list).get<std::vector<std::string>>();
    }
}

void Plugins::reportError(std::string_view reportJson) {
    JNIEnv& env = jni->getEnv();
    const JavaLocalRef report = Jni::toBytes(env, reportJson);
    jni->call(reportErrorMethod, {{.l = report.get()}});
}

void Plugins::stop() {
    jni->call(stopMethod);
}

} // namespace haylen::platform::android
