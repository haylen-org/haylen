#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/platform/Bridge.hpp"

namespace haylen::platform {

// Keeps the screen of a plugin that shows over the app and carries the ends of screens to the engine. Both belong to the process, whose native replies keep the one relay, so a screen outlives the apps that restart under it, and an end that arrives while no app runs waits for the next app. Native code ends screens from any thread.
class ScreenRelay final {
  public:
    // A screen that shows. A screen that the app gave up, with a cancel or a timeout, ends without reaching any app.
    struct Screen {
        std::uint64_t id = 0;
        std::string plugin;
        std::string name;
        core::Json state;
        bool opaque = true;
        bool abandoned = false;
    };

    // How a screen ended, with the screen as it showed. A screen that the platform restored after the end of the process has the id 0.
    struct Ending {
        Screen screen;
        Bridge::Result result;
    };

    // Records the screen that shows from now on, which the engine does only while none shows.
    void show(Screen screen);
    [[nodiscard]] std::optional<Screen> getShowing();

    // Marks the screen given up, so its end reaches no app, even an end that arrived already and waits for the next pump.
    void abandon(std::uint64_t id);

    // Forgets a screen that never reached the platform, which therefore never ends it.
    void forget(std::uint64_t id);

    // Thread-safe entry points for native code. The function `finish` ends the screen that shows with the same id, with a result or a failure the way a platform call is answered, and drops any other end. The function `restore` ends a screen that the platform kept across the end of the process, with the state it saved as JSON text.
    void finish(std::uint64_t id, bool ok, std::string_view resultJson, std::vector<std::vector<std::byte>> buffers = {});
    void restore(std::string plugin, std::string name, std::string_view stateJson, bool ok, std::string_view resultJson, std::vector<std::vector<std::byte>> buffers = {});

    // Ends a screen that no plugin adds on this platform, with the code `noHandler`.
    void refuse(std::uint64_t id, std::string_view plugin, std::string_view name);

    // Hands the ends that arrived since the last call to the engine, in order.
    [[nodiscard]] std::vector<Ending> take();

    // The id of a new screen, unique in the whole process.
    [[nodiscard]] std::uint64_t takeId() noexcept;

  private:
    std::mutex mutex;
    std::optional<Screen> showing;
    std::vector<Ending> endings;
    std::atomic<std::uint64_t> nextId = 1;
};

} // namespace haylen::platform
