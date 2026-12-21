#include "runtime/android/Plugins.hpp"

#include <optional>
#include <utility>

#include "haylen/core/Json.hpp"

namespace haylen::platform::android {

Plugins::Plugins(std::shared_ptr<Jni> value) : jni(std::move(value)) {
    const jclass plugins = jni->findClass("dev/haylen/HaylenPlugins");
    stopMethod = jni->findMethod(plugins, "stop", "()V");
    const Jni::Method idsMethod = jni->findMethod(plugins, "ids", "()[B");
    if (const std::optional<std::string> list = jni->callText(idsMethod)) {
        ids = core::Json::parse(*list).get<std::vector<std::string>>();
    }
}

void Plugins::stop() {
    jni->call(stopMethod);
}

} // namespace haylen::platform::android
