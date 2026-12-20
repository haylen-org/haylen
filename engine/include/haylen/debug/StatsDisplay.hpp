#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/debug/Counters.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::debug {

// The on-screen debug statistics. Compact mode draws a line for each item it shows, the frame rate, draw calls and geometry unless the app picks others, in a corner of the safe area on the screen canvas of the engine, so it works in every app. Full mode shows the debug overlay window instead, where the player picks the items. The display keeps its lines from one frame to the next and reads its numbers only when its text changes, so a frame that shows the same text allocates nothing.
class StatsDisplay final {
  public:
    enum class Mode : std::uint8_t {
        Off,
        Compact,
        Full,
    };

    // The lines of the compact mode: the frame rate and frame time, the draw calls and passes, the vertices and instances, the memory of Lua and textures, the scenes, tweens and timers, the physics bodies and contacts, the particles and the voices.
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

    static constexpr std::size_t kItemCount = 9;

    [[nodiscard]] static std::vector<Item> getDefaultItems();

    [[nodiscard]] bool isShowing(Item item) const noexcept {
        return showing[static_cast<std::size_t>(item)];
    }
    void setShowing(Item item, bool value) noexcept;

    // Shows exactly the items of the list.
    void setItems(const std::vector<Item>& items) noexcept;
    [[nodiscard]] std::vector<Item> getItems() const;

    // Draws the lines in the bottom left corner of the safe area above everything else, sized in points so they read the same at any design resolution. The text takes new numbers a few times per second, so they stay readable, and right away when the display did not draw the frame before or its items changed.
    void drawCompact(core::Engine& engine, const Counters& rendering);

  private:
    static constexpr double kRefreshSeconds = 0.25;
    static constexpr float kTextSize = 13.0F;
    static constexpr float kPadding = 6.0F;
    static constexpr float kMargin = 8.0F;

    // Writes the line of every item it shows from what the engine counts now.
    void format(core::Engine& engine, const Counters& rendering);
    [[nodiscard]] static std::uint64_t countAlive(std::string_view counter);

    std::array<bool, kItemCount> showing{true, true, true, false, false, false, false, false, false};
    std::array<std::string, kItemCount> lines;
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
