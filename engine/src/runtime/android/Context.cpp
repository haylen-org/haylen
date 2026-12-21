#include "runtime/android/Context.hpp"

#include <android/asset_manager_jni.h>

#include <utility>

namespace haylen::platform::android {

// The asset manager of the native side lives only while its Java object does, so the process keeps a global reference to it for good.
void Context::set(JNIEnv& env, jobject javaAssets, std::string folder) {
    if (assets != nullptr) {
        return;
    }

    assets = AAssetManager_fromJava(&env, env.NewGlobalRef(javaAssets));
    filesFolder = std::move(folder);
}

} // namespace haylen::platform::android
