#pragma once

#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/ConnectionScope.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "haylen/platform/SystemColors.hpp"
#include "haylen/platform/SystemInfo.hpp"
#include "haylen/text/Direction.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/ComponentRegistry.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/DragSession.hpp"
#include "haylen/ui/EventQueue.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/GuiAnchor.hpp"
#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/NavigationInput.hpp"
#include "haylen/ui/NodeEvent.hpp"
#include "haylen/ui/Placement.hpp"
#include "haylen/ui/Region.hpp"
#include "haylen/ui/Scaling.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/input/InputRouter.hpp"
#include "haylen/ui/layers/Layer.hpp"
#include "haylen/ui/layers/LayerStack.hpp"
#include "haylen/ui/style/StyleKey.hpp"

namespace haylen::core {
class Scene;
struct SceneView;
} // namespace haylen::core

namespace haylen::graphics {
class Viewport;
}

namespace haylen::ui {
class DebugLayer;
class GuiLayer;
class ImGuiLayer;
class ImageLibrary;
class MessageView;
class PresentationView;
class SoundLibrary;
class TextEditMenuView;
class TextHandlesView;

// Runs the app UI: the layer stack with the GUIs the app mounts, which Dear ImGui still draws in the ImGui layer, the layers of plugins and the debug tools on top, the input router that hands them the input of the player, the themes and the component kinds.
class UiPlugin final : public core::Plugin {
  public:
    // A GUI that mounted or unmounted, which the plugin registers when it starts.
    struct GuiMounted {
        std::shared_ptr<ui::Gui> gui;

        static void describe(core::TypeBuilder<GuiMounted>& type) {
            type.name("GuiMounted").category(core::TypeDescriptor::Category::Event);
        }
    };
    struct GuiUnmounted {
        std::shared_ptr<ui::Gui> gui;

        static void describe(core::TypeBuilder<GuiUnmounted>& type) {
            type.name("GuiUnmounted").category(core::TypeDescriptor::Category::Event);
        }
    };

    UiPlugin();
    ~UiPlugin() override;

    static constexpr std::string_view kService = "haylen.ui.Ui";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    // Keeps an input of the player for the input router, which the UI hears in the order of the plugins, before the scenes.
    void event(const platform::Event& input);

    // Hands the input of the frame to the layers in the stage `haylen.stage.input`, from the top, in the order it arrived.
    void handleInput(core::Engine& engine, const core::Plugin::StageContext& stage);
    void beginFrame(core::Engine& engine, const core::Plugin::StageContext& stage);
    void update(core::Engine& engine, const core::Plugin::StageContext& stage);
    void render(core::Engine& engine, const core::Plugin::StageContext& stage);
    void renderUi(core::Engine& engine, const core::Plugin::StageContext& stage);
    void endFrame(core::Engine& engine, const core::Plugin::StageContext& stage);

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    [[nodiscard]] ui::Backend& getBackend();
    [[nodiscard]] ui::Context& getContext();

    // Adds a layer above or below the GUIs of the app by its order, which draws in its turn and hears the input that the layers above it leave, until its owner ends or it is removed, such as an immediate-mode GUI that a plugin brings. Throws `std::invalid_argument` for a missing layer or a layer the stack holds already.
    void addLayer(std::shared_ptr<ui::Layer> layer, core::Lifetime lifetime);
    bool removeLayer(const ui::Layer& layer);
    [[nodiscard]] const ui::LayerStack& getLayers() const noexcept {
        return layers;
    }

    // The router that hands the input of the player to the layers, which is the stage of the UI in the input order of the engine.
    [[nodiscard]] ui::InputRouter& getInputRouter() noexcept {
        return router;
    }

    // The layer of the windows of the debug tools, which the debug plugin gives the GUI of every window it shows in a frame.
    [[nodiscard]] ui::DebugLayer& getDebugLayer();

    // The layer of the GUIs of the app, which hit tests them and runs the gesture arenas of their pointers.
    [[nodiscard]] const ui::GuiLayer& getGuiLayer() const;
    [[nodiscard]] ui::ImageLibrary& getImages();
    [[nodiscard]] ui::FocusNavigator& getFocus() noexcept {
        return focus;
    }

    // The drag and drop that every GUI shares, which the pointer drags and the focus carries.
    [[nodiscard]] ui::DragSession& getDrag() noexcept {
        return drag;
    }
    [[nodiscard]] const ui::NavigationInput& getNavigationInput() const noexcept {
        return navigationInput;
    }

    // The stacks, tabs, splits, presentations and messages of the app.
    [[nodiscard]] ui::Navigation& getNavigation();
    // The kinds of nodes, which a plugin adds its own kinds to once the UI started.
    [[nodiscard]] ui::ComponentRegistry& getComponents() const;

    [[nodiscard]] std::shared_ptr<ui::Gui> createGui(const core::Json& tree, ui::Placement placement = ui::Placement::Safe) const;

    // GUIs draw in layer order, and GUIs on the same layer in the order they were mounted. A GUI of a scene draws only while its scene shows and goes into the image of its scene during a transition, so it travels with its scene, while a GUI of no scene draws above the scenes the app runs, on the screen above a transition too, where it takes no input until the transition ends. Mounting and unmounting publish `guiMounted` and `guiUnmounted` with the shared pointer of the GUI. A GUI whose collections bind cells refuses to unmount. A GUI whose owner ended unmounts at the start of the next update. Throws `std::invalid_argument` for a GUI of the region placement, which only the navigation mounts as the GUI of a screen.
    void mount(std::shared_ptr<ui::Gui> gui, int layer = 0, const std::shared_ptr<const core::Scene>& scene = nullptr, core::Lifetime lifetime = {});

    // Throws `std::invalid_argument` for a region whose GUI is not mounted or has no node with the id.
    void checkRegion(const ui::Region& region) const;
    bool unmount(const ui::Gui& gui);
    [[nodiscard]] bool isMounted(const ui::Gui& gui) const;

    // Returns the mounted GUI at an address, such as the one the focus navigator names, or nothing when no mounted GUI lives there.
    [[nodiscard]] std::shared_ptr<ui::Gui> findMounted(const ui::Gui* gui) const;

    // Hands out the events of every mounted GUI once per frame, before the app updates, to the listeners of the GUIs and then to the handlers of its nodes, which listen with the lowest priority.
    core::Signal<ui::Gui&, const ui::NodeEvent&> events;

    // Calls the handler with every event of the type `T` that a node of a mounted GUI reports, such as `ui::Collection::Selected`, with the GUI, the event and its value.
    template <typename T, typename Handler> [[nodiscard]] core::Connection on(Handler handler, core::Signal<ui::Gui&, const ui::NodeEvent&>::Options options = {}) {
        // clang-format off
        return events.connect([handler = std::move(handler)](ui::Gui& gui, const ui::NodeEvent& event) {
            if (const T* value = event.as<T>()) {
                handler(gui, event, *value);
            }
        }, options);
        // clang-format on
    }

    // Fires for every GUI that unmounted, once its last events reached the listeners, so what keeps state of the GUI lets go of it.
    core::Signal<const ui::Gui&> guiUnmounted;

    // How a change of theme reaches the screen: at once, without a duration, or as a transition that moves every resolved value from the theme on screen to the new one along a cubic Bézier easing, colors in the Oklab space and the values that cannot move, such as fonts and the styles of components, at the middle. Reduced motion of the system makes every transition instant.
    struct ThemeTransition {
        float duration = 0.0F;
        ui::Theme::Bezier easing{.x1 = 0.2F, .y1 = 0.0F, .x2 = 0.0F, .y2 = 1.0F};
    };

    // The theme the app chose. While the system asks for higher contrast the UI draws the high contrast theme that the chosen theme names with the sounds of the chosen theme, while it asks for reduced transparency it draws the surfaces of the theme opaque, and while it forces its own colors it draws the color roles of the theme in those colors, so `getTheme` returns the theme the UI draws. Throws for a theme whose high contrast theme the UI does not know. A theme starts loading its sounds in the background once it is added, and a theme added again under the name of the theme on screen takes its place at once.
    void addTheme(ui::Theme theme);
    void setTheme(std::string_view name, const ThemeTransition& transition);
    void setTheme(std::string_view name) {
        setTheme(name, ThemeTransition{});
    }

    // Whether a transition between two themes is moving.
    [[nodiscard]] bool isThemeMoving() const noexcept {
        return themeMotion.has_value();
    }
    [[nodiscard]] const std::string& getThemeName() const noexcept {
        return themeName;
    }
    [[nodiscard]] const ui::Theme& getTheme() const noexcept {
        return shownTheme;
    }

    // Returns a registered theme, or null for a name the UI does not know.
    [[nodiscard]] const ui::Theme* findTheme(std::string_view name) const;
    [[nodiscard]] std::vector<std::string> getThemes() const;

    // Registers a theme from its JSON definition on top of the theme named `base`, adds the fonts of its `fontFiles` that no family of the font library answers to the library for as long as the UI runs, and returns the theme name. Throws for a sound file that the package does not hold.
    std::string addTheme(core::Engine& engine, const core::Json& definition, std::string_view base = "dark");
    std::string loadTheme(core::Engine& engine, std::string_view path, std::string_view base = "dark");

    // The direction of the whole UI, which mirrors its layouts and sets the direction its text reads in when right to left. The direction `Auto` follows the direction the localization catalog declares for the current language, and nodes with a direction of their own keep it.
    void setDirection(text::Direction value) noexcept {
        direction = value;
    }
    [[nodiscard]] text::Direction getDirection() const noexcept {
        return direction;
    }

    // How large the interface draws from the next frame, which the `ui` section of `haylen.json` sets at start. The backend reports the design units one UI unit spans that it resolves to.
    void setScaling(const ui::Scaling& value) noexcept {
        scaling = value;
    }
    [[nodiscard]] const ui::Scaling& getScaling() const noexcept {
        return scaling;
    }

    // How much larger the text of the UI draws than the sizes of its themes, or nothing to follow the text scale of the system, which is how the UI starts.
    void setTextScale(std::optional<float> value) noexcept {
        textScale = value;
    }
    [[nodiscard]] const std::optional<float>& getTextScale() const noexcept {
        return textScale;
    }

    // The colors that the UI draws every color role of its theme in, by the meaning of each role, or nothing to follow the colors that the system forces, such as a contrast theme of Windows or the forced colors of a browser, which is how the UI starts. An app gives its own colors for a mode of high contrast of its own, or to check how it looks in forced colors.
    void setForcedColors(std::optional<platform::SystemColors> value) noexcept {
        forcedColors = value;
    }
    [[nodiscard]] const std::optional<platform::SystemColors>& getForcedColors() const noexcept {
        return forcedColors;
    }

    // Shades the screen outside the safe area and outlines it over everything, to check layouts against notches and system bars. The `debug.showSafeArea` option of `haylen.json` turns it on at start.
    void setSafeAreaVisible(bool value) noexcept {
        safeAreaVisible = value;
    }
    [[nodiscard]] bool isSafeAreaVisible() const noexcept {
        return safeAreaVisible;
    }

    // Tell whether a layer of the interface uses the mouse of the app, a finger or the keyboard, as the input router answers, which gameplay input then leaves alone. The mouse of the app is the finger that drives it while `input.touchAsMouse` makes one drive it, and a finger is the UI's when it landed on a touch control or pressed on the UI, until the frame after it lifts.
    [[nodiscard]] bool isUsingPointer() const;
    [[nodiscard]] bool isUsingPointer(std::uint64_t touchId) const;
    [[nodiscard]] bool isUsingKeyboard() const;

  private:
    struct ShownFamily final {
        std::weak_ptr<text::FontFamily> family;
        std::uint64_t revision = 0;
    };

    // Builds a theme that `loadTheme` read from a changed file again on its base, and applies it when it is the current theme, and loads the sounds of the UI read from changed files again.
    void reloadChangedFiles(core::Engine& engine, std::span<const std::string> paths);

    // Whether the UI takes the next press of the back button, while a popup is open or the navigation can go back.
    [[nodiscard]] bool isTakingBack() const;

    // Whether the UI still moves or waits for time to pass, as `ui::Context::requestFrame` asks, a transition or a presentation of the navigation moves, ImGui settles, or events of the GUIs and requests of the person wait for the next update.
    [[nodiscard]] bool isMoving() const;

    friend class ui::Navigation;

    // The layer of the GUIs of presentations, above every GUI of the app.
    static constexpr int kPresentationLayer = std::numeric_limits<int>::max();

    struct Mounted {
        std::shared_ptr<ui::Gui> gui;
        core::Lifetime lifetime{};
        std::weak_ptr<const core::Scene> scene{};
        bool scened = false;
        int layer = 0;
        std::uint64_t order = 0;

        // The screen whose GUI this is, which the navigation mounts and places.
        const ui::Screen* screen = nullptr;

        // The GUI and the node of a region, and the place in the drawing order, which a GUI of a region takes from the GUI of its region.
        std::weak_ptr<ui::Gui> host{};
        std::string hostNode{};
        int drawLayer = 0;
        std::uint64_t drawOrder = 0;
    };

    // A transition between the theme on screen when it started and the theme it moves to, with what differs between them.
    struct ThemeMotion {
        ui::Theme from;
        ui::Theme to;
        ui::Theme::Changes changes;
        ThemeTransition transition;
        float elapsed = 0.0F;
        bool halfPassed = false;
    };

    // Builds the theme the UI draws from the chosen theme and the accessibility settings, and shows it at once or through a transition. Only the kinds of nodes that read a value that changed draw again.
    void applyTheme(const platform::AccessibilitySettings& settings, const ThemeTransition& transition);
    [[nodiscard]] ui::Theme buildShownTheme() const;
    void showTheme(const ui::Theme::Changes& changes);
    void advanceThemeMotion(float delta);

    // The conditions of the system that the blocks of styles read: its colors, its accessibility settings, the pointer of its device and the platform.
    [[nodiscard]] static ui::StyleKey getSystemConditions(core::Engine& engine);
    [[nodiscard]] static ui::StyleKey getPlatformConditions(const platform::SystemInfo& info);
    void checkComponentStyles(const ui::Theme& theme) const;
    void collectGuis(core::Engine& engine, const core::SceneView& view, bool sceneGuis, bool freeGuis);
    [[nodiscard]] const Mounted& findRegionHost(const ui::Region& region) const;

    // Mounts the GUI of a screen in the area of a stack, or as the GUI of a presentation, which draws above every other GUI.
    void mountScreen(const ui::Screen& screen, const ui::Region* region);

    // Lays out the GUI of a screen in the area of another stack, such as when a split collapses.
    void moveScreen(const ui::Gui& gui, const ui::Region& region);

    void add(Mounted entry);
    void drawGui(const Mounted& entry, bool inert);
    void drawPresented(const Mounted& entry, ui::Presentation& presentation, const ui::Navigation::Look& look, bool inert);
    void drawScreenGui(const Mounted& entry, const ui::Navigation::Look& look, const math::Rect& area, math::Vec2 offset, const std::optional<math::Rect>& clip, float lift, bool inert, float opacity);
    void drawAnchored(const Mounted& entry, bool inert);
    void drawLeader(const ui::GuiAnchor::Leader& leader, math::Vec2 pivot, const std::optional<math::Rect>& clip, float opacity);
    [[nodiscard]] static float getLookOpacity(const ui::Navigation::Look& look) noexcept;

    // Whether a GUI laid out in an earlier frame with every picture it shows, which the navigation waits for before a screen moves in.
    [[nodiscard]] bool isComplete(const ui::Gui& gui) const;
    [[nodiscard]] math::Vec2 getLookOffset(const ui::Navigation::Look& look, const math::Rect& area, float riseRoom) const;
    [[nodiscard]] std::optional<math::Rect> findArea(const Mounted& entry) const;
    [[nodiscard]] math::Rect getMessageArea() const;

    // Performs an action that a screen reader asked of an element of the last frame, and hands the elements of this frame to the platform.
    void perform(const platform::Accessibility::Request& request);
    void publishAccessibility(core::Engine& engine);
    [[nodiscard]] math::Rect toFramebuffer(const graphics::Viewport& viewport, const math::Rect& rect) const;
    void deliverEvents();

    // Unmounts the GUIs whose owner ended.
    void unmountEnded();
    void deliver(ui::Gui& gui, const ui::NodeEvent& event);
    void deliverAtOnce(ui::Gui& gui, const ui::NodeEvent& event);
    void prepareGuis();
    // Begins a root window of ImGui that GUIs draw in over the area, or over the whole display without one.
    void beginWindow(const char* name, ImGuiWindowFlags flags, const std::optional<math::Rect>& area = std::nullopt);
    void drawGuis(std::size_t first, std::size_t last, bool inert);
    [[nodiscard]] std::size_t countUnderPresentation() const;
    void drawUnder(core::Engine& engine, std::size_t count);
    void drawLeaving(core::Engine& engine, const core::SceneView& view);
    void drawAbove(core::Engine& engine, const core::SceneView& view);
    void drawCurrent(core::Engine& engine, const core::SceneView& view);
    void drawDebugWindows();
    void drawDebugGuis(const std::vector<std::shared_ptr<ui::Gui>>& tools, const math::Rect& safe);
    // The size of the text of the insets that the safe area overlay shows.
    static constexpr float kSafeAreaLabelSize = 24.0F;

    // The radius of the dot at the end of a leader of an anchored GUI, as a share of the width of its line.
    static constexpr float kLeaderDotScale = 1.75F;

    void drawSafeArea();
    static void drawSafeAreaLabel(ImDrawList& list, const math::Rect& display, const math::Rect& safe, ImU32 color);
    [[nodiscard]] input::ActionMap::Capture getCapture() const;

    // Whether the focus or the navigation answers a press of a navigation action itself.
    [[nodiscard]] bool answers(ui::NavigationInput::Action action) const;
    static void addCapture(input::ActionMap::Capture& capture, const std::vector<input::ActionMap::Binding>& bindings);

    // Returns the file of a TrueType face, or nothing for a bitmap face or a style the family has no face for.
    [[nodiscard]] static std::vector<std::uint8_t> getTrueTypeData(const std::shared_ptr<text::Font>& face);

    // The TrueType files of the faces and fallbacks of a family that ImGui draws, without fallbacks for a family whose regular face is no TrueType font.
    [[nodiscard]] static ui::Backend::FontFiles readFamilyFiles(const text::FontFamily& family);

    // Follows the families of the font library: ImGui takes the TrueType faces of a name that starts answering at once, and of a name whose family or fonts changed between its frames. A name that stops answering keeps its faces in ImGui, while the text of the UI no longer finds it.
    void syncFonts(core::Engine& engine);

    // Hands ImGui the fonts that changed, between its frames, and applies the theme again for the faces that took their place.
    void replaceChangedFonts();

    // Tells the GUIs to measure again when what their nodes show changed size: a picture that arrived, a named image that changed or a font family that found a face.
    void noticeLayoutSources();

    std::unique_ptr<ui::ComponentRegistry> components;
    ui::DragSession drag;
    ui::FocusNavigator focus{drag};
    ui::NavigationInput navigationInput;
    std::unique_ptr<ui::Navigation> navigation;

    // The system back that the focus handed to the navigation, which the next update takes, what draws around presentations and follows their gestures, what draws the handles of touch editing over the GUIs and what draws the messages above everything.
    bool backRequested = false;
    std::unique_ptr<ui::PresentationView> presentationView;
    std::unique_ptr<ui::TextHandlesView> textHandlesView;
    std::unique_ptr<ui::TextEditMenuView> textEditMenuView;
    std::unique_ptr<ui::MessageView> messageView;
    ui::LayerStack layers;
    ui::InputRouter router{layers};
    std::shared_ptr<ui::ImGuiLayer> imguiLayer;
    std::shared_ptr<ui::GuiLayer> guiLayer;
    std::shared_ptr<ui::DebugLayer> debugLayer;

    // The backend of the ImGui layer, while the plugin runs.
    ui::Backend* backend = nullptr;
    std::unique_ptr<ui::Context> context;
    std::map<std::string, ui::Theme, std::less<>> themes;
    std::string themeName = "dark";
    ui::Theme shownTheme = ui::Theme::dark();
    bool shownHighContrast = false;
    bool shownOpaque = false;
    std::optional<platform::SystemColors> shownForcedColors;
    bool motionReduced = false;
    std::optional<ThemeMotion> themeMotion;
    std::optional<float> textScale;
    std::optional<platform::SystemColors> forcedColors;
    std::vector<Mounted> guis;

    // The GUIs whose events the update delivers and those a view draws, kept between frames so they allocate nothing.
    std::vector<Mounted> delivering;
    std::vector<std::shared_ptr<ui::Gui>> ended;
    std::vector<const Mounted*> drawnGuis;
    std::vector<const ui::Gui*> shownGuis;

    // The GUIs that asked for a picture that had nothing to draw yet when they last drew, which a change of the navigation waits for.
    std::vector<const ui::Gui*> waitingGuis;
    std::vector<std::shared_ptr<ui::Gui>> preparing;
    std::vector<platform::Accessibility::Request> accessibilityRequests;
    std::uint64_t nextOrder = 0;
    std::unique_ptr<ui::ImageLibrary> images;
    std::unique_ptr<ui::SoundLibrary> sounds;

    // The base of every theme file that `loadTheme` read, by its asset path.
    std::map<std::string, std::string, std::less<>> themeFiles;

    // The family of each name of the font library as the UI last saw it with the revision of its fonts, the revision of the library then, and the fonts that changed since the last frame of ImGui.
    std::map<std::string, ShownFamily, std::less<>> shownFamilies;
    std::optional<std::uint64_t> libraryRevision;
    std::vector<std::pair<std::string, ui::Backend::FontFiles>> changedFonts;
    std::uint64_t layoutSources = 0;
    double elapsed = 0.0;
    text::Direction direction = text::Direction::LeftToRight;
    bool safeAreaVisible = false;
    ui::Scaling scaling;

    // The points per UI unit the ImGui style took its scroll bar gap at, so a change of scale styles it again.
    float styledPoints = 0.0F;
    bool drawBegun = false;
    bool currentDrawn = false;
    bool guiAppeared = false;
    core::Engine* owner = nullptr;
    core::ConnectionScope listeners;
};

} // namespace haylen::ui
