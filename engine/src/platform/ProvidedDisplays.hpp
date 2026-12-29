#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/OwnedEntries.hpp"
#include "haylen/gpu/Surface.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/Displays.hpp"
#include "haylen/platform/Event.hpp"

namespace haylen::platform {

// The displays that plugins provide, such as the car display of CarPlay, which last for the whole process, so the process keeps the one list and an app that starts again lists them at once. It hands the `Displays` of the running engine what changed and the input of the displays, and every method runs on the frame thread.
class ProvidedDisplays final {
  public:
    // Connects the displays of the engine that starts, which drops the news that came while no engine ran, since a new engine reads every display as it starts.
    void attach(const Displays& value) noexcept;

    // Disconnects the displays when they are still the ones of the running engine, so an engine that stops late never disconnects the one that replaced it.
    void detach(const Displays& value) noexcept;

    // Adds a display that a plugin provides, whose id starts with the id of its plugin and a dot, such as `maps.car`, with the surface that shows its outputs. Throws `std::invalid_argument` for a display without a plugin, an id that does not start with it or an id that a display has already. An id whose display left since the last frame of the app is free, and the app hears that one leave before it hears of the new one.
    void add(Display display, const gpu::Surface& surface);

    // Adds a display like `add`, which the end of its owner removes too, and returns the handle by which the plugin that added it reaches it.
    [[nodiscard]] HaylenHandle add(Display display, const gpu::Surface& surface, const core::Lifetime& owner);

    // Returns the id of the display of a handle, or null for a display that left.
    [[nodiscard]] const std::string* findId(HaylenHandle handle) const noexcept;

    // Removes the display of a handle. Throws `core::ContractError` with `HAYLEN_RESULT_STALE` for one that left.
    void remove(HaylenHandle handle);

    // Changes what a provided display tells, such as its size, its work area or its appearance, with the size of its surface in pixels. Throws `std::invalid_argument` for an id that no provided display has.
    void update(Display display, const gpu::Surface::Size& size);

    // Removes a provided display, which ends its output as `disconnected`.
    void remove(std::string_view id);

    // Tells whether a provided display shows now. Its output hides while it is in the background, and the engine keeps running the frames of the app while a provided display shows, even when the window of the app is in the background, such as a car display while the phone is locked.
    void setForeground(std::string_view id, bool value);

    // Hands the running engine input that a provided display received, which reaches `input::Input` with the id of the display in `Event::display`. Input that comes while no engine runs reaches no app, as the input of a window that no app shows.
    void postInput(std::string_view id, Event event);

    [[nodiscard]] const Displays::Provided* find(std::string_view id) const noexcept;

    [[nodiscard]] std::span<const Displays::Provided> getAll() const noexcept {
        return provided;
    }

    // Whether a provided display shows now.
    [[nodiscard]] bool hasForeground() const noexcept;

    // Asks the running engine to follow the displays again in its next frame, as it does when the platform reports a change.
    void announce();

    // Lets the displays that waited for one of their id to leave the list join it in the next frame.
    void listWaiting();

    // Moves what the provided displays reported since the last frame into the news, which the engine handles like the reports of the platform.
    void takeNews(std::vector<Event>& taken);

  private:
    std::vector<Displays::Provided> provided;
    // The displays that plugins added through the contract, by their ids, which outlive the engines of the process.
    core::OwnedEntries<std::string> owned{[this](const std::string& id) { remove(id); }};
    std::vector<Event> news;
    const Displays* running = nullptr;
};

} // namespace haylen::platform
