#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/debug/Counters.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::debug {

class Monitor;

// The on-screen debug statistics. Compact mode draws a line for each item it shows, the frame rate, draw calls and geometry unless the app picks others, in a corner of the safe area on the screen canvas of the engine, so it works in every app. An item is a line of the engine, which `Item` names, or a monitor of the app or a plugin by its name, so a plugin shows a number of its own with a monitor. Full mode shows the debug overlay window instead, where the player picks the items. The display keeps its lines from one frame to the next and reads its numbers only when its text changes, so a frame that shows the same text allocates nothing.
class StatsDisplay final {
  public:
    enum class Mode : std::uint8_t {
        Off,
        Compact,
        Full,
    };

    // The lines of the compact mode: the frame rate and frame time, the draw calls and passes, the vertices and instances, the memory of scripts and textures, the scenes, tweens and timers, the physics bodies and contacts, the particles and the voices.
    enum class Item : std::uint8_t {
        FrameRate,
        DrawCalls,
        Geometry,
        Memory,
        Counters,
        Physics2D,
        Physics3D,
        Particles2D,
        Audio,
    };

    [[nodiscard]] static std::vector<std::string> getDefaultItems();

    // Whether the item of the name shows, a line of the engine such as `frameRate` or the name of a monitor.
    [[nodiscard]] bool isShowing(std::string_view item) const noexcept;

    // Shows or hides the item of the name. An item that starts to show draws after the others, and an item whose monitor does not exist draws a line that says so.
    void setShowing(std::string_view item, bool value);

    // Shows exactly the items of the list, in its order.
    void setItems(std::vector<std::string> value);
    [[nodiscard]] const std::vector<std::string>& getItems() const noexcept {
        return items;
    }

    // Draws the lines in the bottom left corner of the safe area above everything else, sized in points so they read the same at any design resolution. The text takes new numbers a few times per second, so they stay readable, and right away when the display did not draw the frame before or its items changed.
    void drawCompact(core::Engine& engine, const Counters& rendering);

  private:
    static constexpr double kRefreshSeconds = 0.25;
    static constexpr float kTextSize = 13.0F;
    static constexpr float kPadding = 6.0F;
    static constexpr float kMargin = 8.0F;

    // Writes the line of every item it shows from what the engine counts now and what the monitors sampled last.
    void format(core::Engine& engine, const Counters& rendering);
    static void formatItem(core::Engine& engine, const Counters& rendering, Item item, std::string& line);
    void formatMonitor(std::string_view name, std::string& line) const;
    [[nodiscard]] static std::uint64_t countAlive(std::string_view counter);

    std::vector<std::string> items = getDefaultItems();
    std::vector<std::string> lines;
    std::vector<std::shared_ptr<Monitor>> monitors;
    std::size_t lineCount = 0;
    std::uint64_t drawnFrame = 0;
    double sinceRefresh = 0.0;
    bool itemsChanged = true;
};

} // namespace haylen::debug

namespace haylen::core {

template <> struct EnumNames<haylen::debug::StatsDisplay::Mode> : EnumTable<haylen::debug::StatsDisplay::Mode> {
    static constexpr std::array<Entry, 3> kNames{{{"off", Value::Off}, {"compact", Value::Compact}, {"full", Value::Full}}};
};

template <> struct EnumNames<haylen::debug::StatsDisplay::Item> : EnumTable<haylen::debug::StatsDisplay::Item> {
    static constexpr std::array<Entry, 9> kNames{{{"frameRate", Value::FrameRate}, {"drawCalls", Value::DrawCalls}, {"geometry", Value::Geometry}, {"memory", Value::Memory}, {"counters", Value::Counters}, {"physics2d", Value::Physics2D}, {"physics3d", Value::Physics3D}, {"particles2d", Value::Particles2D}, {"audio", Value::Audio}}};
};

} // namespace haylen::core
