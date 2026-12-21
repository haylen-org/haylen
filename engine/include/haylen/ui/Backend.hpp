#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <bitset>

#include <imgui.h>

#include "haylen/2d/graphics/Box2D.hpp"
#include "haylen/2d/graphics/MeshVertex.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/text/Style.hpp"
#include "haylen/ui/NavigationInput.hpp"
#include "haylen/ui/PopupPlacement.hpp"
#include "haylen/ui/input/KeyEvent.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "haylen/ui/input/PointerFrame.hpp"
#include "haylen/ui/input/TextEvent.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "haylen/ui/paint/NodeEffect.hpp"
#include "haylen/ui/paint/WindowPaint.hpp"

struct ImGuiWindow;

namespace haylen::platform {
class System;
}

namespace haylen::graphics {
class Device;
class Image;
class Viewport;
} // namespace haylen::graphics

namespace haylen::input {
class Input;
}

namespace haylen::ui {

class PointerQueue;
class ScrollArbiter;
class TextSession;

// Runs one Dear ImGui context in design coordinates. It feeds input, keeps the ImGui textures on the GPU and turns the draw lists into meshes of a screen canvas drawn over the app. The ImGui layer of the UI owns it and hands it the input that the input router gives that layer, so ImGui hears input through that layer alone.
class Backend final {
  public:
    // The names of the fonts the UI starts with: the default font of the engine and the monospace font that code and other text with columns draw with.
    static constexpr std::string_view kDefaultFontName = "default";
    static constexpr std::string_view kMonospaceFontName = "monospace";

    // The TrueType or OpenType files of a UI font: its regular face, the bold, italic and bold italic faces it may add, left empty when it has none, and the fallback fonts that draw the characters its faces lack, in order.
    struct FontFiles {
        std::vector<std::uint8_t> regular;
        std::vector<std::uint8_t> bold{};
        std::vector<std::uint8_t> italic{};
        std::vector<std::uint8_t> boldItalic{};
        std::vector<std::vector<std::uint8_t>> fallbacks{};
    };

    Backend(graphics::Device& graphicsDevice, platform::Window& hostWindow, platform::System& hostSystem, std::span<const std::uint8_t> defaultFontData, std::span<const std::uint8_t> monospaceFontData);
    ~Backend();

    Backend(const Backend&) = delete;
    Backend& operator=(const Backend&) = delete;

    // Feed ImGui a pointer, a key or text that the input router handed the ImGui layer. The mouse and a pen drive the pointer of the UI, and the first finger down drives it until it lifts. Each frame takes the pointer inputs that ImGui reads in it, which fill the pointer frame too.
    void handlePointer(const PointerEvent& event);

    // Feeds the pointer frame alone with a pointer that a GUI took, while ImGui sees the pointer away, so only the nodes of the GUIs hear its press, its drag and its release.
    void recordPointer(const PointerEvent& event);
    void handleKey(const KeyEvent& event);
    void handleText(const TextEvent& event);

    // Whether a window of ImGui that holds no GUI takes the pointer at a point in UI units, such as a window of `haylen.imgui` or a debug window, or whether an open popup keeps the pointer from the window there, which ImGui then hears so it closes the popup. The GUIs answer for the windows they drew in.
    [[nodiscard]] bool coversPoint(math::Vec2 point) const;

    // Records that a GUI or an area of the UI drew into the root window of ImGui being built, whose pointer the GUIs then answer for from the next frame.
    void noteGuiWindow(ImGuiID id);

    // Returns the id of the root window that the pointer is over at a point in UI units, where a GUI or a node of its own drew in the last frame, or 0 over no window, or over a window that an open popup keeps the pointer from, which Dear ImGui then hears so it closes the popup.
    [[nodiscard]] std::uint32_t findPointerWindow(math::Vec2 point) const;

    // Follows the focus of the window, which the engine publishes as `windowFocusGained` and `windowFocusLost`.
    void setFocused(bool value);

    // Follows the area of the on-screen keyboard in design units, empty while it is hidden, which the engine publishes as `keyboardShown` and `keyboardHidden`.
    void setKeyboardArea(const math::Rect& designArea);

    // Starts a frame over the visible area of the viewport. A frame the app left open, which happens when a script fails halfway, is closed first. The navigation actions that another layer of the UI holds stay up for ImGui.
    void beginFrame(float deltaSeconds, const graphics::Viewport& viewport, const input::Input& input, const NavigationInput& navigation, const std::bitset<NavigationInput::kActionCount>& withheld = {});

    // Takes the safe area of the viewport again, which the frame may change after it began, such as a scene that simulates the safe area of a device as it starts, so the GUIs lay out in the safe area of the frame they draw in.
    void noticeSafeArea(const graphics::Viewport& viewport) noexcept;

    // Ends the frame and draws it with the renderer, leaving out the windows that `renderWindow` drew already.
    void render(graphics2d::Renderer2D& renderer);

    // Draws a window that ended before the frame ends, such as the GUIs of a scene that leaves through a transition into an image of its own, with its child windows and the windows that began inside it, its popups and the flights of its shared elements.
    void renderWindow(graphics2d::Renderer2D& renderer, const ImGuiWindow& root);

    // Keeps every window that begins between the two calls out of `render`, with its child windows, popups and the windows of its components, in a group that `renderDeferred` draws once the frame ended, such as the GUIs of no scene, which reach the screen above a transition, or the windows of the debug tools, which draw in the debug layer.
    void beginDeferring(const void* group);
    void endDeferring();
    void renderDeferred(graphics2d::Renderer2D& renderer, const void* group);

    [[nodiscard]] bool isFrameActive() const noexcept {
        return frameActive;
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

    // The pointer of the UI in the current frame, which the components read their presses, drags and releases from.
    [[nodiscard]] const PointerFrame& getPointer() const noexcept {
        return pointer;
    }

    // Whether the pointer stands inside an area in UI units and inside the clip of the window being built, which hides what a scroll area scrolled out of sight.
    [[nodiscard]] bool isPointerIn(const math::Rect& area) const;

    // Returns the frame of a tooltip of a size by the pointer of the UI inside the popup area: above a finger, and below and after a mouse or a pen, or on the other side where the room is short, keeping the side of the frame before. Without a pointer there is no frame.
    [[nodiscard]] std::optional<math::Rect> placeTooltip(math::Vec2 size);

    // Places the next tooltip of a drag by the pointer of the UI, after a mouse or a pen and above a finger, where Dear ImGui places the tooltips of its drags, even past the edge of the display.
    void placeDragTooltip() const;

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

    // Converts between design coordinates and UI coordinates, whose origin is the top left of the visible area.
    [[nodiscard]] math::Vec2 toUi(math::Vec2 designPoint) const noexcept {
        return (designPoint - origin) / scale;
    }
    [[nodiscard]] math::Vec2 toDesign(math::Vec2 uiPoint) const noexcept {
        return uiPoint * scale + origin;
    }

    // The visible and safe areas in ImGui coordinates, whose origin is the top left of the visible area.
    [[nodiscard]] math::Rect getDisplayRect() const noexcept;
    [[nodiscard]] math::Rect getSafeRect() const noexcept {
        return safeRect;
    }

    // True while the mouse is over a window of ImGui that holds no GUI or ImGui holds an item, so the app can ignore that input. It is false while a finger drives the pointer of ImGui, as the input router answers for each finger. The GUIs answer for the mouse over what they drew.
    [[nodiscard]] bool isUsingPointer() const;
    [[nodiscard]] bool isUsingKeyboard() const;

    // How many presses of the mouse and of fingers the UI received, so a focus that a GUI asks for yields to a press that came after it.
    [[nodiscard]] std::uint64_t getPressCount() const noexcept {
        return pressCount;
    }

    // Whether ImGui or the input of the UI has still to settle in the next frames: input that ImGui keeps in its queue for the next frame, a press of the mouse that waits for ImGui to move the pointer to it, a move of the focus whose result ImGui applies in the next frame, a text field that edits and blinks its caret, the UI that glides above the keyboard or a gesture of a wheel that waits for its pause.
    [[nodiscard]] bool isSettling() const;

    // A touch control marks its area in UI coordinates every frame it draws, and the UI plugin hands the areas of the frame to the input, so a finger that lands on one belongs to the touch controls until it lifts and the app never sees it.
    void addTouchControl(const math::Rect& area);
    [[nodiscard]] std::span<const math::Rect> getTouchControls() const noexcept {
        return touchControls;
    }

    // Shows a cursor shape for this frame while the UI has the pointer, such as the cursor a node asks for, in place of the one ImGui chooses.
    void setCursor(platform::Window::Cursor value) noexcept {
        requestedCursor = value;
    }

    // Tells that the item that holds the pointer follows it while held, such as a slider, so a finger that travels keeps it. Every other item lets go of a finger that travels past the slop or shares the screen with another finger, so a swipe or a pinch never clicks it. The windows of `haylen.imgui` keep every finger.
    void keepDrag(ImGuiID item) noexcept {
        dragKeeper = item;
    }
    void markImmediateWindow();

    // Returns an ImGui reference for an app texture, valid until the end of the frame.
    [[nodiscard]] ImTextureRef getTextureReference(const graphics::Texture& texture);

    // Replays a part of the draw list of a node at this point of the draw list of the window being built, inside the clip of the items around it, once the frame renders, in a canvas whose coordinates are UI coordinates.
    void addSegment(const DrawListPlayer::Segment& segment);

    // An area in UI coordinates whose content fades out toward its edges.
    struct Fade {
        math::Rect area;
        graphics2d::Renderer2D::Fade edges;
    };

    // Fades the alpha of what the window being built draws from here until `popFade` out toward the edges of the area, the child windows it begins included, so whatever lies below shows through, as the renderer fades its draws.
    void pushFade(const Fade& fade);
    void popFade();

    // Keeps the effects of a node for the frame and returns their place among those of the frame. Effects that group draw what the window being built draws from here until `popEffect` as one image, the child windows it begins included, within the clip of the window.
    std::size_t pushEffect(std::shared_ptr<const NodeEffect> effect);
    void popEffect(std::size_t index);

    // Clips what the window being built draws from here until `popEffectClip` by the clip of the effects at the place `index`, the child windows it begins included.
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

    // The paint that the GUIs recorded into a window in this frame, whose draw list names it, such as for checks of which windows the GUIs drew in.
    [[nodiscard]] std::span<const WindowPaint::Command> getPaint(const ImDrawList& list) const noexcept {
        return paint.find(&list);
    }

    // What the draw lists of the frame draw, in UI coordinates, such as for checks of where a component draws.
    [[nodiscard]] DrawListPlayer::Drawn inspect() const {
        return player.inspect();
    }

    // Draws what follows without input until `endInert`: its items take no pointer or keyboard, such as those of the GUIs under a presentation.
    void beginInert();
    void endInert();

    // Adds a font under a name and returns its regular face. Fonts are sized when drawn, so one font serves every size, and a fallback draws the characters a face lacks with its em square as large as the em square of that face.
    ImFont* addFont(const std::string& name, FontFiles files);

    // Puts the files of a font that changed, such as one that hot reload saw saved, in place of the files its faces read. It runs between frames of ImGui, whose atlas a frame holds, and a broken file keeps the font as it was.
    void replaceFont(const std::string& name, FontFiles files);

    // Returns the face of a font for a style, which is the regular face for a style the font has no face for.
    [[nodiscard]] ImFont* getFont(std::string_view name, bool bold = false, bool italic = false) const;

    // ImGui sizes a font by the height of a face from its ascent to its descent, so this returns that height for the face of a style at the size of its em square, which is the size ImGui draws it at.
    [[nodiscard]] float getFontHeight(std::string_view name, float size, bool bold = false, bool italic = false) const;
    [[nodiscard]] bool hasFont(std::string_view name) const {
        return fonts.contains(name);
    }

    [[nodiscard]] ImGuiContext* getImGuiContext() const noexcept {
        return imguiContext;
    }
    void makeCurrent() const;

    // The text fields of the UI edit through this session, which keeps the focused field in step with the text input of the window.
    [[nodiscard]] TextSession& getTextSession() noexcept;

    // Whether a text field of the UI or an input of an ImGui window of the app takes text, so the keys that type it press nothing else.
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
    [[nodiscard]] float getKeyboardCover(const math::Rect& area) const noexcept;

    // The top of the on-screen keyboard in UI units, or nothing while it is hidden.
    [[nodiscard]] std::optional<float> getKeyboardTop() const noexcept;

    // The display and safe areas moved up by the keyboard offset, where every GUI places what it draws, its anchored nodes, dialogs, windows, toasts and popups alike, so the whole UI moves together and a focused field always moves with it.
    [[nodiscard]] math::Rect getLiftedDisplayRect() const noexcept;
    [[nodiscard]] math::Rect getLiftedSafeRect() const noexcept;

    // The area that popups, menus and tooltips stay inside: the lifted safe area above the top of the on-screen keyboard, inside the margin that the UI keeps around popups.
    [[nodiscard]] math::Rect getPopupArea() const noexcept;

  private:
    struct Recovery;

    // A face of a UI font and its height from ascent to descent in em squares.
    struct Face {
        ImFont* font = nullptr;
        float height = 1.0F;
    };

    // The faces of a UI font, without a font for a style it has no face for, and the files they and their fallbacks read.
    struct Typeface {
        Face regular;
        Face bold{};
        Face italic{};
        Face boldItalic{};
        std::vector<const std::uint8_t*> files{};
    };

    // App textures shown by the UI get identifiers with the top bit set, so they never collide with the atlas textures ImGui asks for.
    static constexpr ImTextureID kAppTextureBit = ImTextureID{1} << 63U;
    static constexpr float kBaseFontSize = 28.0F;

    // ImGui windows of the app scroll by this many font sizes for each step of a wheel.
    static constexpr float kImGuiScrollFonts = 5.0F;

    // The farthest in pixels of the screen that ImGui lets the segments of a curve stray from the true curve.
    static constexpr float kCurveTolerance = 0.2F;

    // How far a tooltip keeps after and below a mouse in points of the cursor and above a finger, and how far above the tip of a mouse it keeps clear when it lies above the mouse.
    static constexpr float kTooltipMouseGapX = 16.0F;
    static constexpr float kTooltipMouseGapY = 10.0F;
    static constexpr float kTooltipFingerGap = 20.0F;
    static constexpr float kTooltipClearBeforeY = 8.0F;
    static constexpr float kTooltipHoverShift = 1.0F;

    [[nodiscard]] std::optional<ImVec2> getTooltipReference() const;
    [[nodiscard]] static ImGuiKey toImGuiKey(input::Key key) noexcept;
    [[nodiscard]] static platform::Window::Cursor toCursor(ImGuiMouseCursor value) noexcept;
    [[nodiscard]] static graphics::Image toImage(ImTextureData& texture);
    [[nodiscard]] static math::Color toColor(ImU32 value) noexcept;
    [[nodiscard]] static float readHeight(const std::string& name, std::span<const std::uint8_t> data);

    // Checks every file of a font before any reaches ImGui, so a broken one registers nothing.
    static void checkFiles(const std::string& name, const FontFiles& files);
    [[nodiscard]] static Backend& getOwner(ImGuiContext* context);
    [[nodiscard]] static math::Rect getClip(const ImDrawCmd& command) noexcept;
    [[nodiscard]] static const char* getClipboardText(ImGuiContext* context);
    static void setClipboardText(ImGuiContext* context, const char* text);
    static void resetRenderState(const ImDrawList* list, const ImDrawCmd* command);

    // Clips what follows by the clip of an effect until the pop, through the rounded clip of the renderer or a mask of its shape.
    static void pushEffectClip(graphics2d::Renderer2D& renderer, const NodeEffect& effect);
    static void popEffectClip(graphics2d::Renderer2D& renderer, const NodeEffect& effect);

    // Whether every corner of the shape of a clip rounds alike along both axes, which the rounded clip of the renderer draws.
    [[nodiscard]] static bool isRoundClip(const graphics2d::Box2D& shape) noexcept;

    [[nodiscard]] Face addFace(const std::string& name, std::vector<std::uint8_t> bytes, std::span<const std::span<std::uint8_t>> fallbacks);
    [[nodiscard]] const Face& findFace(std::string_view name, bool bold, bool italic) const;
    void handleMouse(const PointerEvent& event);
    void handleTouch(const PointerEvent& event);
    void pushPointer(const PointerFrame::Input& input, bool tap = false);
    void queuePointer(const PointerEvent& event, bool imgui);
    void takePointerInputs(float seconds);
    void handleTextAction(const TextEvent& event);
    void feedGamepad(const input::Input& input, const NavigationInput& navigation, const std::bitset<NavigationInput::kActionCount>& withheld);

    // Closes every popup that no component drew in the last frame, such as the dialog of a node that was hidden or of a GUI that was unmounted, so it never keeps the pointer and cancel from the windows under it.
    static void closeAbandonedPopups();

    [[nodiscard]] bool isFollowingTouch() const;
    void releaseTravelledTouch();
    void releaseLiftedTouch();
    void yieldFocusToPress();
    void updateAtlas(ImTextureData& texture);
    void updateTextures(ImDrawData& data);
    static void collectLists(const ImGuiWindow& window, std::vector<const ImDrawList*>& lists);
    void collectFrame(std::vector<const ImDrawList*>& lists) const;
    [[nodiscard]] static bool beganInside(const ImGuiWindow& window, const ImGuiWindow& root) noexcept;
    void drawLists(graphics2d::Renderer2D& renderer, std::span<const ImDrawList* const> lists);
    void drawList(const ImDrawList& list);

    // Adds a command of the paint of the GUIs to the window being built, with the clip it has at this point and the indices that ImGui drew into the window before it.
    void record(WindowPaint::Kind kind, std::size_t index);
    void replay(const WindowPaint::Command& command);

    // Draws the triangles that ImGui drew into a list from the index `first` up to the index `end`, so the paint recorded between them draws in its place.
    void drawMeshes(const ImDrawList& list, std::size_t first, std::size_t end);
    [[nodiscard]] const graphics::Texture* findTexture(ImTextureID id) const;

    graphics::Device& device;
    platform::Window& window;
    platform::System& system;
    std::unique_ptr<Recovery> recovery;
    std::unique_ptr<TextSession> textSession;
    std::unique_ptr<ScrollArbiter> scrollArbiter;
    std::unique_ptr<PointerQueue> pointerQueue;
    PointerFrame pointer;

    // Whether the finger that lifted in this frame taps, which a finger that travelled past the slop or shared the screen never does.
    std::optional<bool> liftedTap;
    ImGuiContext* imguiContext = nullptr;
    std::vector<std::vector<std::uint8_t>> fontData;
    std::map<std::string, Typeface, std::less<>> fonts;
    std::unordered_map<ImTextureID, graphics::Texture> atlasTextures;

    // The app textures the frame shows, few enough to find by a walk, in storage that frames reuse.
    std::vector<graphics::Texture> frameTextures;
    DrawListPlayer player;
    WindowPaint paint;
    std::vector<Fade> fades;
    std::vector<std::shared_ptr<const NodeEffect>> effects;
    std::vector<const ImDrawList*> renderedLists;
    std::vector<const ImDrawList*> drawnLists;
    std::vector<const ImDrawList*> frameLists;
    // The lists of the windows that wait for `renderDeferred`, each with its group.
    struct DeferredList {
        const void* group = nullptr;
        const ImDrawList* list = nullptr;
    };
    std::vector<DeferredList> deferredLists;
    const void* deferringGroup = nullptr;
    int deferredFrom = 0;
    std::vector<graphics2d::MeshVertex> meshVertices;
    std::vector<std::uint32_t> meshIndices;
    graphics2d::Renderer2D* rendering = nullptr;
    ImTextureID nextAtlasTexture = 1;
    math::Vec2 origin;
    float scale = 1.0F;
    float pointsPerUnit = 1.0F;
    math::Vec2 density{1.0F, 1.0F};
    math::Rect safeRect;
    std::vector<math::Rect> touchControls;
    [[nodiscard]] const ImGuiWindow* findWindowAt(math::Vec2 point) const;

    // Whether a window is one of Dear ImGui alone, such as one of `haylen.imgui` or the debug tools, which no GUI drew in.
    [[nodiscard]] bool isImGuiWindow(const ImGuiWindow* candidate) const;

    // The root windows that GUIs and areas of the UI drew into in the last frame, and in the frame being built.
    std::vector<ImGuiID> guiWindows;
    std::vector<ImGuiID> guiWindowsDrawing;

    // Whether the inputs that the queue takes next reach ImGui, which a pointer that a GUI took never does.
    bool queueingForImGui = true;
    ImGuiID dragKeeper = 0;
    std::vector<ImGuiID> immediateWindows;
    std::optional<std::uint64_t> primaryTouch;
    bool touchShared = false;
    bool touchReachesImGui = false;
    bool fingerOnEditingControl = false;
    std::uint64_t pressCount = 0;
    std::optional<math::Vec2> pointerPosition;
    std::string clipboard;
    platform::Window::Cursor cursor = platform::Window::Cursor::Default;
    std::optional<platform::Window::Cursor> requestedCursor;
    bool frameActive = false;
    std::optional<PopupPlacement::Side> tooltipSide;
    int tooltipFrame = -1;

    // Ends with the backend, so a read of the clipboard that the system answers later pastes into no field of a UI that is gone.
    core::LifetimeSource lifetime;
};

} // namespace haylen::ui
