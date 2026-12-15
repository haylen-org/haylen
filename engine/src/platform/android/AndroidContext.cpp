#include "platform/android/AndroidContext.hpp"

#include <android/asset_manager_jni.h>

#include <utility>

namespace haylen::platform {

AAssetManager* AndroidContext::assets = nullptr;
std::filesystem::path& AndroidContext::filesFolder = *new std::filesystem::path();

// The asset manager of the native side lives only while its Java object does, so the process keeps a global reference to it for good.
void AndroidContext::set(JNIEnv& env, jobject javaAssets, std::string folder) {
    if (assets != nullptr) {
        return;
    }

    assets = AAssetManager_fromJava(&env, env.NewGlobalRef(javaAssets));
    filesFolder = std::move(folder);
}

} // namespace haylen::platform
