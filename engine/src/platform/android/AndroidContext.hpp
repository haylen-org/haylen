#pragma once

#include <android/asset_manager.h>
#include <jni.h>

#include <filesystem>
#include <string>

namespace haylen::platform {

// What the app reaches through the context of its process, which `HaylenEngine` hands over right after it loads the native library, before any activity or hold starts the app: the assets of the APK, which hold the bundled package, and the files folder of the app. They last for the process.
class AndroidContext final {
  public:
    // Keeps the asset manager of the context and the files folder once, on the thread that loaded the library.
    static void set(JNIEnv& env, jobject assets, std::string filesFolder);

    [[nodiscard]] static AAssetManager& getAssets() noexcept {
        return *assets;
    }

    [[nodiscard]] static const std::filesystem::path& getFilesFolder() noexcept {
        return filesFolder;
    }

  private:
    static AAssetManager* assets;
    static std::filesystem::path& filesFolder;
};

} // namespace haylen::platform
