#pragma once

#include <jni.h>

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/input/GamepadMotion.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/PackageReader.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/Fold.hpp"
#include "haylen/platform/Orientation.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/Window.hpp"
#include "platform/DeviceScreenService.hpp"
#include "platform/NativeVideoDecoder.hpp"
#include "runtime/RuntimePlugin.hpp"
#include "runtime/android/Activity.hpp"

namespace haylen::platform::android {

// The services of Android, which reach the activity through JNI: the platform, its displays, the screen of the activity with its insets, orientation, bars, gestures, fold and cutouts, the Android parts of plugins, why it blocked a connection, the accessibility tree, the controllers, the outputs of the app in presentations on other displays, the video decoder of the media codecs, the fonts of the font matcher and the headphones of the route of the audio output. The activity fills its display and hands the links that open the app to the activity that runs.
class Services final {
  public:
    // Provides the services, with the pieces of JNI of the Java VM and the instance of each capability, which the calls of the Java side reach through the process.
    static void provide(RuntimePlugin& runtime, JavaVM& vm);
    [[nodiscard]] static std::shared_ptr<io::Package> openBundledPackage();

    // Opens the folder `licenses` of the app with the notices of what it ships.
    [[nodiscard]] static std::shared_ptr<io::Package> openNotices();

    [[nodiscard]] static std::unique_ptr<NativeVideoDecoder> openVideo(std::shared_ptr<io::PackageReader> file, std::string_view path);

  private:
    [[nodiscard]] static DeviceScreenService::Functions describeScreen(const std::shared_ptr<Activity>& activity);
    static void lockOrientation(Activity& activity, Orientation value, const std::function<void(SystemAnswer answer)>& callback);
    [[nodiscard]] static std::optional<Fold> getFold(Activity& activity);
    static void getCutouts(Activity& activity, std::vector<math::Rect2D>& cutouts);
    [[nodiscard]] static std::filesystem::path getUserDataDirectory(std::string_view identifier);
    [[nodiscard]] static std::filesystem::path getCacheDirectory(std::string_view identifier);
    [[nodiscard]] static std::filesystem::path getAppGroupFolder(std::string_view group);
    [[nodiscard]] static math::Rect2D getWindowFrame();
    [[nodiscard]] static std::filesystem::path getContentStoreDirectory(std::string_view identifier);
    static void setGamepadMotion(input::GamepadMotion::Sensors sensors);
};

} // namespace haylen::platform::android
