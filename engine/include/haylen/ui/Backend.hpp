#pragma once

#include <bitset>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "haylen/2d/graphics/Box2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/input/PressSeries.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/InputClock.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/ui/NavigationInput.hpp"
#include "haylen/ui/PopupPlacement.hpp"
#include "haylen/ui/input/FlingLimits.hpp"
#include "haylen/ui/input/KeyEvent.hpp"
#include "haylen/ui/input/KeyState.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "haylen/ui/input/PointerFrame.hpp"
#include "haylen/ui/input/TextEvent.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "haylen/ui/paint/NodeEffect.hpp"
#include "haylen/ui/paint/Panes.hpp"

namespace haylen::platform {
class System;
}

namespace haylen::graphics {
class Viewport;
}

namespace haylen::input {
class Input;
}

namespace haylen::ui {

class PointerQueue;
class ScrollArbiter;
class TextSession;

// Runs the frame of the UI in design coordinates: it takes the pointer, the keys and the text that the GUI layer hands it, keeps the panes that the GUIs paint into with their clips, and replays the paint of the panes into a screen canvas drawn over the app.
class Backend final {
  public:
    Backend(Panes& framePanes, platform::Window& hostWindow, platform::System& hostSystem);
    ~Backend();

    Backend(const Backend&) = delete;
    Backend& operator=(const Backend&) = delete;

    // Hears a pointer, a key or text that reached the GUI layer. The mouse and a pen drive the pointer of the UI, and the first finger down drives it until it lifts. Each frame takes the pointer inputs that it reads, which fill the pointer frame.
    void handlePointer(const PointerEvent& event);
    void handleKey(const KeyEvent& event);

    // Returns whether the text asks the focus to move on from the field that edits, as the tab key of a native field does, which no key tells.
    [[nodiscard]] bool handleText(const TextEvent& event);

    // Returns the pane that takes the pointer at a point in UI units, the topmost pane with input that drew there in the last frame.
    [[nodiscard]] std::optional<Panes::Id> findPointerPane(math::Vec2 point) const {
        return panes.findAt(point, frameActive);
    }

    // The pane that takes the pointer at a point, or the one it draws right over, such as the popup that holds the field whose edit menu lies there.
    [[nodiscard]] std::optional<Panes::Id> findPointerBase(math::Vec2 point) const;

    // Begins a pane that the GUIs paint into until `endPane`, and the pane that the GUIs paint into, which is nothing outside every pane.
    void beginPane(const Panes::Options& options);
    void endPane();
    [[nodiscard]] std::optional<Panes::Id> getPane() const noexcept {
        return panes.getCurrent();
    }

    // Takes the next rank of a floating pane, such as a window that comes to the front.
    [[nodiscard]] std::uint64_t takePaneRank() noexcept {
        return panes.takeRank();
    }

    [[nodiscard]] const Panes& getPanes() const noexcept {
        return panes;
    }

    // The pane of an id that began in this frame, such as for checks of what the GUIs painted into it.
    [[nodiscard]] const Panes::Pane* findPane(Panes::Id id) const noexcept {
        return panes.find(id);
    }

    // Clips what the GUIs paint from here until `popClip` to an area in UI coordinates within the clip around it, and the clip at this point.
    void pushClip(const math::Rect2D& area) {
        panes.pushClip(area);
    }
    void popClip() {
        panes.popClip();
    }
    [[nodiscard]] math::Rect2D getClip() const noexcept {
        return panes.getClip();
    }

    // Takes what tells the moment that counts as now for the input, which is that of the engine for the UI of an app and `platform::InputClock::now` before.
    // Takes the refresh of the display that the next frame shows at, in seconds of `platform::InputClock`, or 0 where the platform tells none, which places the drags of a finger whose samples come at times of their own.
    void setRefresh(double seconds) noexcept;
    [[nodiscard]] double getRefresh() const noexcept {
        return refresh;
    }

    void setInputClock(platform::InputClock::Source value) noexcept {
        inputClock = std::move(value);
    }

    // Follows the focus of the window, which the engine publishes as `windowFocusGained` and `windowFocusLost`.
    void setFocused(bool value);

    // Lets go of what the player holds when the GPU device is lost, after which the UI hears no input until the next one, and gives the native field the text of the field being edited again.
    void loseInput();

    // Follows the area of the on-screen keyboard in design units, empty while it is hidden, which the engine publishes as `keyboardShown` and `keyboardHidden`.
    void setKeyboardArea(const math::Rect2D& designArea);

    // Starts a frame over the visible area of the viewport. A frame the app left open, which happens when a script fails halfway, is closed first. The navigation actions that `withheld` marks, which a node or a layer above the GUIs holds, read as up in the keys of the frame.
    void beginFrame(float deltaSeconds, const graphics::Viewport& viewport, const input::Input& input, const NavigationInput& navigation, const std::bitset<NavigationInput::kActionCount>& withheld = {});

    // Takes the safe area of the viewport again, which the frame may change after it began, such as a scene that simulates the safe area of a device as it starts, so the GUIs lay out in the safe area of the frame they draw in.
    void noticeSafeArea(const graphics::Viewport& viewport) noexcept;

    // Ends the frame and draws the panes without a group with the renderer.
    void render(graphics2d::Renderer2D& renderer);

    // Where a node stands among the commands of the panes of the frame: the pane that is open and the count of its commands so far.
    struct Cut {
        Panes::Id pane = 0;
        std::size_t command = 0;
    };

    [[nodiscard]] Cut getCut() const;

    // Draws again what the panes drew in this frame from the cut on, in the order they drew, into the open canvas of the renderer, such as the content of the GUIs over a native view, with the fades, groups and clips of effects that were open at the cut.
    void replayFrom(graphics2d::Renderer2D& renderer, const Cut& cut);

    // Whether the paint of a pane lies over the paint of another one in this frame, which holds once both drew.
    [[nodiscard]] bool isPaneOver(Panes::Id pane, Panes::Id under) const noexcept;

    // The panes whose paint lies over the paint of a pane in this frame, from the bottom, which holds once all of them drew.
    [[nodiscard]] std::span<const Panes::Id> getPanesOver(Panes::Id under) const noexcept;

    // Whether a pane paints anything in an area in UI coordinates, whichever node or part of the UI painted it, such as a tooltip or the row that the pointer drags.
    [[nodiscard]] bool isPaintingIn(Panes::Id pane, const math::Rect2D& area) const;

    // The area that a floating window, a popup, a message or the edit menu of a field keeps from the pointer of what lies under it, and an empty one for a pane without input and for the panes of the GUIs, whose nodes take the pointer.
    [[nodiscard]] math::Rect2D getTakenArea(Panes::Id pane) const noexcept;

    // Draws the panes of a group that have not drawn yet in the order they stack, such as the GUIs of a scene that leaves through a transition into an image of its own, the GUIs of no scene above a transition or the GUIs of the debug tools in the debug layer.
    void renderPanes(graphics2d::Renderer2D& renderer, const void* group);

    // Ends the frame and draws the panes without a group into a render target that clears to the color first, such as the GUIs of a surface of the UI, which leave the cursor of the window alone.
    void renderInto(graphics2d::Renderer2D& renderer, const graphics::RenderTarget& target, math::Color clear);

    [[nodiscard]] bool isFrameActive() const noexcept {
        return frameActive;
    }

    // The count of the frames that began, which tells a frame from the one before it.
    [[nodiscard]] std::uint64_t getFrame() const noexcept {
        return frame;
    }

    // The design units one UI unit spans, which the next frame takes, so the interface grows or shrinks without changing its layout in UI units.
    [[nodiscard]] float getScale() const noexcept {
        return scale;
    }
    void setScale(float value) noexcept {
        scale = value;
    }

    // The points of the screen one UI unit spans in the current frame, from the scale and the density of the screen.
    [[nodiscard]] float getPointsPerUnit() const noexcept {
        return pointsPerUnit;
    }

    // Takes how the system takes a finger: how its lists fling, and the points that the finger travels before a press becomes a drag. The UI sets them before each frame.
    void setTouch(const FlingLimits& flings, float slopPoints) noexcept;
    [[nodiscard]] const FlingLimits& getFlingLimits() const noexcept {
        return flingLimits;
    }

    // Whether a finger lifted fast enough to fling and no frame read its release yet, so the app has not shown the fling, such as one that stood still.
    [[nodiscard]] bool isFlingWaiting() const;

    // The pointer of the UI in the current frame, which the components read their presses, drags and releases from.
    [[nodiscard]] const PointerFrame& getPointer() const noexcept {
        return pointer;
    }

    // Takes how close two presses follow each other to count as one series, which the frames from the next one on read.
    void setPressSeries(const input::PressSeries& value) noexcept {
        pointer.setPressSeries(value);
    }

    // Tells the pointer of the UI that a gesture around the pressed node took the press of a pointer, such as an area that a finger scrolls, which changes nothing for a pointer that does not drive the UI.
    void takePress(PointerEvent::Device device, std::uint64_t id);

    // The button that a pointer that goes down presses, where a left press of the mouse with the Control key held on a Mac is a right press, as every app of the Mac reads it.
    [[nodiscard]] input::MouseButton getPressButton(const PointerEvent& down) const;

    // Whether the pointer stands inside an area in UI units and inside the clip of the paint at this point, which hides what a scroll area scrolled out of sight.
    [[nodiscard]] bool isPointerIn(const math::Rect2D& area) const;

    // Returns the frame of a tooltip of a size by the pointer of the UI inside the popup area: above a finger, and below and after a mouse or a pen, or on the other side where the room is short, keeping the side of the frame before. Without a pointer there is no frame.
    [[nodiscard]] std::optional<math::Rect2D> placeTooltip(math::Vec2 size);

    // The gestures of the wheels, the trackpads and the fingers that scroll the areas of the UI.
    [[nodiscard]] ScrollArbiter& getScrollArbiter() noexcept {
        return *scrollArbiter;
    }
    [[nodiscard]] const ScrollArbiter& getScrollArbiter() const noexcept {
        return *scrollArbiter;
    }

    // The framebuffer pixels one UI unit covers in the current frame, which pictures rasterize for.
    [[nodiscard]] math::Vec2 getDensity() const noexcept {
        return density;
    }

    // The point of design space at the top left of the UI in the current frame.
    [[nodiscard]] math::Vec2 getOrigin() const noexcept {
        return origin;
    }

    // Converts a point of UI coordinates into the framebuffer pixels of the window in the current frame.
    [[nodiscard]] math::Vec2 toFramebuffer(math::Vec2 uiPoint) const noexcept {
        return framebufferOrigin + uiPoint * density;
    }

    // Converts between design coordinates and UI coordinates, whose origin is the top left of the visible area.
    [[nodiscard]] math::Vec2 toUi(math::Vec2 designPoint) const noexcept {
        return (designPoint - origin) / scale;
    }
    [[nodiscard]] math::Vec2 toDesign(math::Vec2 uiPoint) const noexcept {
        return uiPoint * scale + origin;
    }

    // The visible and safe areas in UI coordinates, whose origin is the top left of the visible area.
    [[nodiscard]] math::Rect2D getDisplayRect() const noexcept {
        return {0.0F, 0.0F, displaySize.x, displaySize.y};
    }
    [[nodiscard]] math::Rect2D getSafeRect() const noexcept {
        return safeRect;
    }

    // The keys and the navigation actions of the frame.
    [[nodiscard]] const KeyState& getKeys() const noexcept {
        return keys;
    }

    // How many presses of the mouse and of fingers the UI received, so a focus that a GUI asks for yields to a press that came after it.
    [[nodiscard]] std::uint64_t getPressCount() const noexcept {
        return pressCount;
    }

    // Whether the input of the UI has still to settle in the next frames: pointer inputs that the queue keeps for the next frame, the UI that glides above the keyboard or a gesture of a wheel that waits for its pause.
    [[nodiscard]] bool isSettling() const;

    // Whether moves, presses or releases of the pointer still wait for a frame of their own.
    [[nodiscard]] bool hasWaitingPointer() const;

    // A touch control marks its area in UI coordinates every frame it draws, and the UI plugin hands the areas of the frame to the input, so a finger that lands on one belongs to the touch controls until it lifts and the app never sees it.
    void addTouchControl(const math::Rect2D& area);
    [[nodiscard]] std::span<const math::Rect2D> getTouchControls() const noexcept {
        return touchControls;
    }

    // Shows a cursor shape for this frame while the UI has the pointer, such as the cursor a node asks for, in place of the arrow.
    void setCursor(platform::Window::Cursor value) noexcept {
        requestedCursor = value;
    }

    // Replays a part of the draw list of a node at this point of the paint of the pane being built, inside the clip at this point, once the frame renders, in a canvas whose coordinates are UI coordinates.
    void addSegment(const DrawListPlayer::Segment& segment);

    // An area in UI coordinates whose content fades out toward its edges.
    struct Fade {
        math::Rect2D area;
        graphics2d::Renderer2D::Fade edges;
    };

    // Fades the alpha of what the pane being built paints from here until `popFade` out toward the edges of the area, the panes it begins included, so whatever lies below shows through, as the renderer fades its draws.
    void pushFade(const Fade& fade);
    void popFade();

    // Keeps the effects of a node for the frame and returns their place among those of the frame. Effects that group draw what the pane being built paints from here until `popEffect` as one image, the panes it begins included, within the clip at this point.
    std::size_t pushEffect(std::shared_ptr<const NodeEffect> effect);
    void popEffect(std::size_t index);

    // Clips what the pane being built paints from here until `popEffectClip` by the clip of the effects at the place `index`, the panes it begins included.
    void pushEffectClip(std::size_t index);
    void popEffectClip(std::size_t index);

    // The effects the frame pushed so far, in the order they were pushed.
    [[nodiscard]] std::span<const std::shared_ptr<const NodeEffect>> getEffects() const noexcept {
        return effects;
    }

    // The fades the frame pushed so far, in the order they were pushed.
    [[nodiscard]] std::span<const Fade> getFades() const noexcept {
        return fades;
    }

    // What the draw lists of the frame draw, in UI coordinates, such as for checks of where a component draws.
    [[nodiscard]] DrawListPlayer::Drawn inspect() const {
        return player.inspect();
    }

    // The text fields of the UI edit through this session, which keeps the focused field in step with the text input of the window.
    [[nodiscard]] TextSession& getTextSession() noexcept;

    // Whether a text field of the UI takes text, so the keys that type it press nothing else.
    [[nodiscard]] bool isEditingText() const noexcept;

    // The system the UI runs on, whose clipboard the text fields read and write and whose conventions their keys follow.
    [[nodiscard]] platform::System& getSystem() const noexcept {
        return system;
    }

    // Carries out a command of an edit menu on the field being edited, which the edit menu of the system or the one of the UI picked. A paste reads the clipboard of the system, which may ask the person first, and pastes its text once the system answers, and the other commands apply as the field draws next.
    void runEditCommand(std::uint64_t field, platform::TextInput::EditCommand command);

    // How far up the UI moves so the focused text field stays above the on-screen keyboard, in UI units.
    [[nodiscard]] float getKeyboardOffset() const noexcept;

    // How much of the bottom of an area of the screen the on-screen keyboard covers, in UI units, which an area that scrolls adds to the end of its content so the person scrolls what lies under the keyboard above it.
    [[nodiscard]] float getKeyboardCover(const math::Rect2D& area) const noexcept;

    // The top of the on-screen keyboard in UI units, or nothing while it is hidden.
    [[nodiscard]] std::optional<float> getKeyboardTop() const noexcept;

    // The display and safe areas moved up by the keyboard offset, where every GUI places what it draws, its anchored nodes, dialogs, windows, toasts and popups alike, so the whole UI moves together and a focused field always moves with it.
    [[nodiscard]] math::Rect2D getLiftedDisplayRect() const noexcept;
    [[nodiscard]] math::Rect2D getLiftedSafeRect() const noexcept;

    // The area that popups, menus and tooltips stay inside: the lifted safe area above the top of the on-screen keyboard, inside the margin that the UI keeps around popups.
    [[nodiscard]] math::Rect2D getPopupArea() const noexcept;

  private:
    // A finger on the screen, with where it stands in UI units and in the pixels of the framebuffer.
    struct Finger {
        std::uint64_t id = 0;
        math::Vec2 position{};
        math::Vec2 framebufferPosition{};
    };

    // How far popups, menus and tooltips keep from the edges of the safe area and from the top of the on-screen keyboard, in UI units.
    static constexpr float kPopupMargin = 3.0F;

    // How far a tooltip keeps after and below a mouse in points of the cursor and above a finger, and how far above the tip of a mouse it keeps clear when it lies above the mouse.
    static constexpr float kTooltipMouseGapX = 16.0F;
    static constexpr float kTooltipMouseGapY = 10.0F;
    static constexpr float kTooltipFingerGap = 20.0F;
    static constexpr float kTooltipClearBeforeY = 8.0F;
    static constexpr float kTooltipHoverShift = 1.0F;

    [[nodiscard]] std::optional<math::Vec2> getTooltipReference() const;

    // Clips what follows by the clip of an effect until the pop, through the rounded clip of the renderer or a mask of its shape.
    static void pushEffectClip(graphics2d::Renderer2D& renderer, const NodeEffect& effect);
    static void popEffectClip(graphics2d::Renderer2D& renderer, const NodeEffect& effect);

    // Whether every corner of the shape of a clip rounds alike along both axes, which the rounded clip of the renderer draws.
    [[nodiscard]] static bool isRoundClip(const graphics2d::Box2D& shape) noexcept;

    void handleMouse(const PointerEvent& event);
    void handleTouch(const PointerEvent& event);
    void pushPointer(const PointerFrame::Input& input);

    // Lets another finger go on with the press and the scroll of the finger that drives the UI, from where it stands.
    void handOver(const Finger& finger, double seconds);
    void takePointerInputs(float seconds);
    [[nodiscard]] bool handleTextAction(const TextEvent& event);

    // Marks the navigation actions that read as up in the keys of the frame: those that `withheld` marks, and while a text field takes text, those whose keys type it, so Space types a space and Enter starts a new line while gamepad buttons still accept and cancel.
    [[nodiscard]] std::bitset<NavigationInput::kActionCount> findUpActions(const input::Input& input, const NavigationInput& navigation, const std::bitset<NavigationInput::kActionCount>& withheld) const;

    // Adds a command of the paint of the GUIs to the pane that is open, with the clip at this point.
    void record(Panes::Command::Kind kind, std::size_t index);
    void replay(const Panes::Command& command);
    void drawPanes(graphics2d::Renderer2D& renderer, std::span<const Panes::Pane* const> stacked);
    void replayPanes(std::span<const Panes::Pane* const> stacked);

    platform::Window& window;
    platform::System& system;
    KeyState keys;
    std::unique_ptr<TextSession> textSession;
    std::unique_ptr<ScrollArbiter> scrollArbiter;
    platform::InputClock::Source inputClock = &platform::InputClock::now;
    double refresh = 0.0;
    std::unique_ptr<PointerQueue> pointerQueue;
    PointerFrame pointer;
    DrawListPlayer player;
    Panes& panes;
    std::vector<const Panes::Pane*> stackedPanes;
    std::vector<Panes::Id> drawnPanes;
    std::vector<const Panes::Command*> reopened;
    std::vector<Fade> fades;
    std::vector<std::shared_ptr<const NodeEffect>> effects;
    graphics2d::Renderer2D* rendering = nullptr;
    math::Vec2 origin;
    math::Vec2 displaySize;
    float scale = 1.0F;
    float pointsPerUnit = 1.0F;
    FlingLimits flingLimits;
    math::Vec2 density{1.0F, 1.0F};
    math::Vec2 framebufferOrigin;
    math::Rect2D safeRect;
    std::vector<math::Rect2D> touchControls;
    std::vector<Finger> fingers;
    std::optional<std::uint64_t> primaryTouch;
    bool touchShared = false;
    bool fingerOnEditingControl = false;
    bool focusLost = false;

    // A left press with the Control key held on a Mac reads as a right press, and so does its release.
    bool controlClick = false;
    std::uint64_t pressCount = 0;
    std::optional<math::Vec2> pointerPosition;
    platform::Window::Cursor cursor = platform::Window::Cursor::Default;
    std::optional<platform::Window::Cursor> requestedCursor;
    bool frameActive = false;
    std::uint64_t frame = 0;
    std::optional<PopupPlacement::Side> tooltipSide;
    std::uint64_t tooltipFrame = 0;

    // Ends with the backend, so a read of the clipboard that the system answers later pastes into no field of a UI that is gone.
    core::LifetimeSource lifetime;
};

} // namespace haylen::ui
