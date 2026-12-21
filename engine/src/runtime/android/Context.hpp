#pragma once

#include <android/asset_manager.h>
#include <jni.h>

#include <filesystem>
#include <string>

namespace haylen::platform::android {

// What the app reaches through the context of its process, which `HaylenEngine` hands over right after it loads the native library, before any activity or hold starts the app: the assets of the APK, which hold the bundled package, and the files folder of the app. They last for the process.
class Context final {
  public:
    // Keeps the asset manager of the context and the files folder once, on the thread that loaded the library.
    void set(JNIEnv& env, jobject assets, std::string filesFolder);

    [[nodiscard]] AAssetManager& getAssets() const noexcept {
        return *assets;
    }

    [[nodiscard]] const std::filesystem::path& getFilesFolder() const noexcept {
        return filesFolder;
    }

  private:
    AAssetManager* assets = nullptr;
    std::filesystem::path filesFolder;
};

} // namespace haylen::platform::android
