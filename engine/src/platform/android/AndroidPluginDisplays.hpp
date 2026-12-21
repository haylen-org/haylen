#pragma once

#include <android/native_window.h>
#include <jni.h>

#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>

#include "haylen/gpu/Surface.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/Event.hpp"

namespace haylen::platform {

class AndroidOutputs;
class AndroidRuntime;

// The displays that the plugins of the process show the app on through `HaylenDisplay` of the Java side, each on the `Surface` of the plugin, such as the surface that the Car App Library hands a navigation app. The Java side calls it from any thread, and it hands every change to `Displays` on the frame thread, or at once while no frame thread runs. A display that goes waits, within a bound, until a frame let go of its window, since Android may end the surface once the plugin returns.
class AndroidPluginDisplays final {
  public:
    AndroidPluginDisplays(std::shared_ptr<AndroidRuntime> frames, std::shared_ptr<AndroidOutputs> windows);

    // Adds the display `<plugin>.<name>` on the surface, with its size in pixels and the pixels in a point, which shows the app from the start. Throws `std::invalid_argument` for an id that a display of a plugin has already.
    void add(JNIEnv& env, std::string id, std::string plugin, std::string title, jobject surface, int width, int height, float density);

    // Changes the part of the display that nothing covers, in pixels of its surface, and its appearance, with 0 where the plugin does not tell, 1 for light and 2 for dark.
    void setWorkArea(std::string_view id, const math::Rect2D& pixels);
    void setAppearance(std::string_view id, int appearance);

    void setForeground(std::string_view id, bool value);

    // Hands the app the input of the display, a scroll in points with the phase of `Event::ScrollPhase` or a key named as scripts name keys.
    void postScroll(std::string_view id, float x, float y, int phase);
    void postKey(std::string_view id, std::string_view key, bool pressed);

    void remove(std::string_view id);

  private:
    struct Entry {
        ANativeWindow* window = nullptr;
        Display display;
        gpu::Surface::Size size;
    };

    [[nodiscard]] Entry& find(std::string_view id);

    // Hands the frame thread what the display tells now.
    void update(const Entry& entry) const;

    std::shared_ptr<AndroidRuntime> runtime;
    std::shared_ptr<AndroidOutputs> outputs;
    std::mutex mutex;
    std::unordered_map<std::string, Entry> entries;
};

} // namespace haylen::platform
