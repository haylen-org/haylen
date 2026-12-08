#pragma once

#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/input/GamepadButton.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/input/MouseButton.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/plugins/UiPlugin.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "support/EngineFixture.hpp"
#include "support/RecordedEvent.hpp"

struct ImDrawData;
struct ImDrawList;

namespace haylen::test {

// A running engine with GUIs mounted from JSON, the input a player would give them and the events they report.
class UiFixture {
  public:
    // The frames after a swipe that let every motion it started settle.
    static constexpr int kSettleFrames = 60;

    explicit UiFixture(std::map<std::string, std::string> files = {});
    virtual ~UiFixture() = default;

    UiFixture(const UiFixture&) = delete;
    UiFixture& operator=(const UiFixture&) = delete;

    [[nodiscard]] core::Engine& getEngine() noexcept {
        return fixture->engine();
    }
    [[nodiscard]] EngineFixture& getFixture() noexcept {
        return *fixture;
    }
    [[nodiscard]] plugins::UiPlugin& getUi();

    std::shared_ptr<ui::Gui> mount(const std::string& json, ui::Placement placement = ui::Placement::Screen, int layer = 0);
    void frames(int count = 1);

    void pointer(platform::Event::Type type, math::Vec2 point, input::MouseButton pressed = input::MouseButton::Left);
    void touch(platform::Event::Type type, std::uint64_t id, math::Vec2 point);
    void click(math::Vec2 point);
    void click(const ui::Gui& gui, std::string_view id);
    void drag(math::Vec2 from, math::Vec2 to, int steps = 4);

    // Drags a finger from one point to another over some frames, rests it until its speed is gone, lifts it and runs the frames that let the content settle.
    void swipe(math::Vec2 from, math::Vec2 to, int steps = 10);

    // Turns the mouse wheel over a point by steps, or moves a trackpad by points when `precise` is set, with positive deltas scrolling up, and runs a frame.
    void wheel(math::Vec2 point, float delta, float horizontal = 0.0F, bool precise = false);

    // Presses and releases a key or a gamepad button, running a frame after each.
    void key(input::Key code);
    void button(input::GamepadButton pressed);
    void stick(math::Vec2 value);
    void type(std::u32string_view text);

    [[nodiscard]] float getMetric(ui::Theme::Metric role);

    // The frames that a transition of the theme takes, with two to spare.
    [[nodiscard]] int getTransitionFrames();

    // Labels of the text "Line 1" and on, as JSON nodes separated by commas.
    [[nodiscard]] static std::string labels(int count);

    // What the draw lists of the GUIs drew in the last frame, in UI coordinates after the transforms and tints of their nodes.
    [[nodiscard]] static ui::DrawListPlayer::Drawn inspect(plugins::UiPlugin& ui);

    // Whether a draw list of the last frame replayed inside a clip cut to the area, within a distance, in UI coordinates.
    [[nodiscard]] static bool hasClip(plugins::UiPlugin& ui, const math::Rect& area, float tolerance = 0.0F);

    // The first text of the last frame whose characters are the content, which throws when none drew, so a test never reads a text that is missing.
    [[nodiscard]] static ui::DrawListPlayer::DrawnText findDrawnText(plugins::UiPlugin& ui, std::string_view content);

    // The component of a GUI with an id, which throws when the GUI holds none, so a test never reads a component that is missing.
    [[nodiscard]] static ui::Component& getComponent(const ui::Gui& gui, std::string_view id);
    [[nodiscard]] const math::Rect& getBounds(const ui::Gui& gui, std::string_view id) const;

    // What the UI drew in its last frame and the draw list of the window that the GUIs share, which throw before the UI drew, so a test never reads a frame that is missing.
    [[nodiscard]] static const ImDrawData& getDrawData(plugins::UiPlugin& ui);
    [[nodiscard]] static const ImDrawList& getGuiDrawList(plugins::UiPlugin& ui);
    [[nodiscard]] bool isFocused(const ui::Gui& gui, std::string_view id);

    // The id of the collection item that holds the focus, empty outside collections.
    [[nodiscard]] std::string getFocusedItem();
    [[nodiscard]] std::vector<std::string> getEventNames() const;
    [[nodiscard]] const RecordedEvent& getLastEvent() const;
    [[nodiscard]] const RecordedEvent& findLastEvent(std::string_view name) const;
    // Stops copying the events, for a test that measures what delivering them costs.
    void stopRecording() {
        connection.disconnect();
    }

    void clearEvents() noexcept {
        events.clear();
    }

  protected:
    // A fixture of the GUIs of the engine that the fixture runs, such as one that runs Lua.
    explicit UiFixture(std::unique_ptr<EngineFixture> engineFixture);

  private:
    std::unique_ptr<EngineFixture> fixture;
    std::vector<RecordedEvent> events;
    core::Connection connection;
};

} // namespace haylen::test
