#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::ui {
class Gui;
class NodeEvent;
} // namespace haylen::ui

namespace haylen::debug {

// A window of the debug tools, such as the statistics and the inspector, which `DebugPlugin::addWindow` adds. The debug plugin shows every window that is shown as a GUI of `haylen.ui` in the theme `debug`, above every GUI of the app and inside the safe area, where the person moves it by its title bar, scrolls its body and closes it. The window gives the nodes of its body once, when it first shows, then changes them on its GUI as it updates, hears the events of its nodes and learns when the person closed it.
class DebugWindow {
  public:
    // The edge of the safe area that the window first shows along.
    enum class Side : std::uint8_t {
        Start,
        End,
    };

    static constexpr math::Vec2 kSize{720.0F, 860.0F};

    // The id of the node that holds the body, whose children a window replaces to show another body.
    static constexpr std::string_view kBodyId = "debugBody";

    DebugWindow() = default;
    virtual ~DebugWindow() = default;

    DebugWindow(const DebugWindow&) = delete;
    DebugWindow& operator=(const DebugWindow&) = delete;

    [[nodiscard]] virtual std::string_view getTitle() const = 0;
    [[nodiscard]] virtual bool isShown() const = 0;

    // The size the window first shows at, in UI units, which the safe area bounds.
    [[nodiscard]] virtual math::Vec2 getSize() const {
        return kSize;
    }
    [[nodiscard]] virtual Side getSide() const {
        return Side::Start;
    }

    // The nodes of the body, a JSON array of node trees of `haylen.ui`, which the window builds each time it shows again after it closed.
    [[nodiscard]] virtual core::Json buildBody() = 0;

    // Changes the nodes of the body on the GUI of the window, `seconds` of real time after the frame that updated it last, in every frame that shows it.
    virtual void update(ui::Gui& gui, double seconds) = 0;

    // Hears an event of a node of the body.
    virtual void hear(ui::Gui& gui, const ui::NodeEvent& event) = 0;

    // The person closed the window.
    virtual void close() = 0;
};

} // namespace haylen::debug

namespace haylen::core {

template <> struct EnumNames<haylen::debug::DebugWindow::Side> : EnumTable<haylen::debug::DebugWindow::Side> {
    static constexpr std::array<Entry, 2> kNames{{{"start", Value::Start}, {"end", Value::End}}};
};

} // namespace haylen::core
