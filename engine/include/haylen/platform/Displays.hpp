#pragma once

#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Lifetime.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/gpu/Surface.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/SystemDisplaysClient.hpp"

namespace haylen::core {
class EventBus;
}

namespace haylen::platform {

class ProvidedDisplays;

// The displays of the device as the app sees them: the list that the engine reads when it starts and again whenever the platform reports a change, which publishes `displayConnected`, `displayDisconnected` and `displayChanged` for each display that the change touched, and the display that shows the window, whose change publishes `windowDisplayChanged`. A browser lists every screen once the person lets the page see them through `requestEveryScreen`. The list holds the displays of the system and then the displays that plugins provide, such as the car display of CarPlay, which last for the whole process in its `ProvidedDisplays`, so an app that starts again lists them at once. The engine owns it, and every method and callback runs on the frame thread.
class Displays final {
  public:
    // A display that a plugin provides, with the surface that the GPU device draws its outputs into and whether it shows now, which a display in the background does not.
    struct Provided {
        Display display;
        gpu::Surface surface;
        bool foreground = true;

        // Whether the app still lists a display that had the id and left since its last frame, so this one joins the list in the frame after the app heard that the other one left.
        bool waiting = false;
    };

    // The events of the displays, which carry the id and the name of the display, valid while the event is delivered.
    struct DisplayConnected {
        std::string_view display;
        std::string_view name;

        static void describe(core::TypeBuilder<DisplayConnected>& type) {
            type.name("DisplayConnected").category(core::TypeDescriptor::Category::Event).field<&DisplayConnected::display>("display").field<&DisplayConnected::name>("name");
        }
    };
    struct DisplayDisconnected {
        std::string_view display;
        std::string_view name;

        static void describe(core::TypeBuilder<DisplayDisconnected>& type) {
            type.name("DisplayDisconnected").category(core::TypeDescriptor::Category::Event).field<&DisplayDisconnected::display>("display").field<&DisplayDisconnected::name>("name");
        }
    };
    struct DisplayChanged {
        std::string_view display;
        std::string_view name;

        static void describe(core::TypeBuilder<DisplayChanged>& type) {
            type.name("DisplayChanged").category(core::TypeDescriptor::Category::Event).field<&DisplayChanged::display>("display").field<&DisplayChanged::name>("name");
        }
    };
    struct WindowDisplayChanged {
        std::string_view display;

        static void describe(core::TypeBuilder<WindowDisplayChanged>& type) {
            type.name("WindowDisplayChanged").category(core::TypeDescriptor::Category::Event).field<&WindowDisplayChanged::display>("display");
        }
    };

    static void addEvents(core::TypeRegistry& types);

    // Lists the displays of the system that `haylen.platform.SystemDisplays` reads with the displays that plugins provide, which the process keeps, and hears what changes in them while the engine runs.
    Displays(SystemDisplaysClient system, ProvidedDisplays& provided, core::EventBus& events);
    ~Displays();

    Displays(const Displays&) = delete;
    Displays& operator=(const Displays&) = delete;

    [[nodiscard]] std::span<const Display> getAll() const noexcept;

    // Returns the display with the id, or null when no such display is connected.
    [[nodiscard]] const Display* find(std::string_view id) const noexcept;

    // Returns the display that shows the window. A window on a display that the engine has not heard of yet, between a move and the report of the displays that follows it, counts as on the primary display.
    [[nodiscard]] const Display& getWindowDisplay() const noexcept;

    // Whether the device has displays that the list leaves out until the person lets the app see every screen, as a browser tells before `requestEveryScreen`.
    [[nodiscard]] bool hasUnlisted() const noexcept {
        return unlisted;
    }

    // Asks the platform to list every display, which a browser does once the person lets the page see every screen, and calls back on the frame thread with `Granted` once the list can hold them, or with `Denied` or `Unsupported` and the sentence that says why, which `refresh` follows to read the displays that a granted request added. Every other platform lists every display already and answers `Granted`. The end of the owner drops the answer.
    void requestEveryScreen(std::function<void(SystemAnswer answer)> callback, core::Lifetime owner = {});

    // Reads the displays again and publishes what changed, the displays that went away first.
    void refresh();

    // Reads the display of the window again and publishes a change.
    void refreshWindowDisplay();

  private:
    [[nodiscard]] const Display& getPrimary() const noexcept;
    [[nodiscard]] std::vector<Display> read() const;

    SystemDisplaysClient system;
    ProvidedDisplays& plugins;
    core::EventBus& events;
    std::vector<Display> displays;
    std::string windowDisplay;
    bool unlisted = false;
};

} // namespace haylen::platform
