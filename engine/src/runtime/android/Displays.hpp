#pragma once

#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/platform/Display.hpp"

namespace haylen::platform::android {

// The displays that the display manager of Android reports on the UI thread, with the display that shows the activity, or none while no activity runs, which the frame thread reads.
class Displays final {
  public:
    // The display of the window that `HaylenDisplays` reports while no activity shows the app.
    static constexpr int kNoWindow = -1;

    // Keeps the displays of the JSON that `HaylenDisplays` writes and tells the running app that they changed.
    void receive(std::string_view json, int windowDisplay);

    [[nodiscard]] std::vector<Display> getDisplays();
    // The id of the display that shows the activity, empty while no activity runs.
    [[nodiscard]] std::string getWindowDisplayId();

  private:
    std::mutex mutex;
    std::vector<Display> displays;
    std::string windowDisplayId;
};

} // namespace haylen::platform::android
