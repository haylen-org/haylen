#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/ConnectionScope.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/LiveObjects.hpp"
#include "haylen/core/NamedStack.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/localization/FormatterClient.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "haylen/platform/NativeViewsClient.hpp"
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
#include "haylen/ui/LanguageProviders.hpp"
#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/NavigationInput.hpp"
#include "haylen/ui/NodeEvent.hpp"
#include "haylen/ui/Placement.hpp"
#include "haylen/ui/Region.hpp"
#include "haylen/ui/Scaling.hpp"
#include "haylen/ui/Surface.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/accessibility/AccessibilityProviders.hpp"
#include "haylen/ui/input/InputRouter.hpp"
#include "haylen/ui/layers/Layer.hpp"
#include "haylen/ui/layers/LayerStack.hpp"
#include "haylen/ui/layout/LayoutStats.hpp"
#include "haylen/ui/paint/PaintStats.hpp"
#include "haylen/ui/paint/Panes.hpp"
#include "haylen/ui/style/StyleKey.hpp"
#include "haylen/ui/style/StyleStats.hpp"
#include "haylen/ui/tools/GuiInspector.hpp"

namespace haylen::core {
class Scene;
struct SceneView;
} // namespace haylen::core

namespace haylen::graphics {
class Viewport;
}

namespace haylen::graphics2d {
class DrawList2D;
} // namespace haylen::graphics2d

namespace haylen::platform {
class EmbeddedRuntime;
}

namespace haylen::ui {
class DebugLayer;
class DerivedThemes;
class EdgeBackView;
class FileDrag;
class GuiHost;
class GuiLayer;
class ImageLibrary;
class MessageView;
class NativeViewCompositor;
class PixelReads;
class PresentationView;
class SoundLibrary;
class SurfaceRunner;
class TextEditMenuView;
class TextHandlesView;
class ThemeFiles;
class ThemeFonts;
class VideoLibrary;

// The UI of an app: the layer stack with the GUIs the app mounts in the layer of the GUIs, the layers of plugins and the debug tools on top, the input router that hands them the input of the player, the themes, the navigation and the component kinds. The built-in plugin `haylen.ui` owns it and provides it as the source-only service `haylen.ui.Ui`, which C++ code finds with `engine.getService<ui::Ui>()`, and runs it in the stages of the frame.
class Ui final {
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

    Ui();
    ~Ui();
    Ui(const Ui&) = delete;
    Ui& operator=(const Ui&) = delete;
    Ui(Ui&&) = delete;
    Ui& operator=(Ui&&) = delete;

    static constexpr std::string_view kService = "haylen.ui.Ui";

    // Starts the UI in an engine with the lifetime of the plugin that runs it, which owns what the UI registers, and the native views of the platform, which an absent client leaves to the placeholders of the nodes, and stops it.
    void start(core::Engine& engine, core::Lifetime lifetime, platform::NativeViewsClient nativeViewsClient, localization::FormatterClient formatter);
    void stop(core::Engine& engine);

    // Keeps an input of the player for the input router, which the UI hears in the order of the plugins, before the scenes.
    void event(const platform::Event& input);

    // Hands the input of the frame to the layers in the stage `haylen.stage.input`, from the top, in the order it arrived.
    void handleInput(core::Engine& engine, const core::Plugin::StageContext& stage);
    void beginFrame(core::Engine& engine, const core::Plugin::StageContext& stage);
    void update(core::Engine& engine, const core::Plugin::StageContext& stage);
    void render(core::Engine& engine, const core::Plugin::StageContext& stage);
    void renderUi(core::Engine& engine, const core::Plugin::StageContext& stage);

    // Draws the GUIs of every surface into its target in the stage `haylen.stage.prepareRender`, before any view draws, so what shows a target shows what its GUIs drew in the same frame.
    void drawSurfaces(core::Engine& engine, const core::Plugin::StageContext& stage);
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

    // The focus that the keys, the gamepads and the remotes move: that of the surface that holds the keys, or that of the screen.
    [[nodiscard]] const ui::FocusNavigator& getKeysFocus() const noexcept;

    // Takes the focus away from the GUIs of the screen and of every surface.
    void clearFocus();

    // What holds the keys, the gamepads and the remotes: a control or a play area of the screen, or of the surface that holds the keys in its place, or nothing.
    [[nodiscard]] ui::FocusNavigator::Owner getFocusOwner() const noexcept;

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
    // The providers of what screen readers read for what plugins draw without nodes, such as a game in a play area.
    [[nodiscard]] ui::AccessibilityProviders& getAccessibilityProviders() noexcept {
        return accessibilityProviders;
    }
    // The providers of the language services of code editors, such as the suggestions of a language.
    [[nodiscard]] ui::LanguageProviders& getLanguageProviders() noexcept {
        return languageProviders;
    }

    // Makes a GUI from a tree, which the UI ends when it stops, mounted or not and whoever still holds it, so the nodes of a kind never outlive the UI that knows the kind.
    [[nodiscard]] std::shared_ptr<ui::Gui> createGui(const core::Json& tree, ui::Placement placement = ui::Placement::Safe);

    // Where a GUI mounts: its layer, the scene that it travels with, the surface that it draws on in place of the screen, and the owner whose end unmounts it.
    struct MountOptions {
        int layer = 0;
        std::shared_ptr<const core::Scene> scene{};
        ui::Surface* surface = nullptr;
        core::Lifetime owner{};
    };

    // GUIs draw in layer order, and GUIs on the same layer in the order they were mounted. A GUI of a scene draws only while its scene shows and goes into the image of its scene during a transition, so it travels with its scene, while a GUI of no scene draws above the scenes the app runs, on the screen above a transition too, where it takes no input until the transition ends. Mounting and unmounting publish `guiMounted` and `guiUnmounted` with the shared pointer of the GUI. A GUI whose collections bind cells or whose composite nodes make their children refuses to unmount. A GUI whose owner ended unmounts at the start of the next update. Throws `std::invalid_argument` for a GUI of the region placement, which only the navigation mounts as the GUI of a screen.
    void mount(std::shared_ptr<ui::Gui> gui);
    void mount(std::shared_ptr<ui::Gui> gui, MountOptions options);

    // Makes a surface of a render target, or of an output on another display, where GUIs mount with their own layout, focus and input until its owner ends, the app closes it or its output closes, after which they unmount. Throws `std::invalid_argument` as `ui::Surface` does and for an output that another surface shows.
    [[nodiscard]] std::shared_ptr<ui::Surface> createSurface(const ui::Surface::Options& options, core::Lifetime lifetime = {});
    [[nodiscard]] std::shared_ptr<ui::Surface> createSurface(std::shared_ptr<platform::Output> output, core::Lifetime lifetime = {});

    // Hands the GUIs of a surface a pointer in its UI units at once, and returns whether they take it, by the rule that the GUIs of the screen follow, so the caller hands a pointer that they leave to what lies behind the surface, such as the world around a panel. Throws `std::invalid_argument` for a surface that the UI did not make or that ended, and for a position that is not finite.
    bool pointer(const ui::Surface& surface, const ui::PointerEvent& event);

    // The surface that takes the keys, the text and the navigation of the player in place of the screen, such as a panel that the player turned to, or null for the screen, which is how the UI starts. Throws `std::invalid_argument` for a surface that the UI did not make or that ended.
    void setFocusedSurface(const ui::Surface* value);
    [[nodiscard]] const ui::Surface* getFocusedSurface() const noexcept;

    // The surface that a GUI is mounted on, or null for a GUI of the screen, and the context it draws with, whose units its bounds are in.
    [[nodiscard]] const ui::Surface* findSurface(const ui::Gui& gui) const;
    [[nodiscard]] ui::Context& getContext(const ui::Gui& gui);

    // A place where GUIs drew in the last frame, the screen, which has no surface, or a surface, with the context that they draw with.
    struct View {
        ui::Context* context = nullptr;
        std::shared_ptr<ui::Surface> surface{};
    };

    // Replaces the list by the screen and then every surface that drew in the last frame, in the order they were made.
    void collectViews(std::vector<View>& out) const;

    // What the layout, the style and the paint of the GUIs of the screen and of every surface that shows did in the last frame.
    struct FrameStats {
        ui::LayoutStats layout;
        ui::StyleStats style;
        ui::PaintStats paint;
    };
    [[nodiscard]] FrameStats getLastStats() const;

    // Throws `std::invalid_argument` for a region whose GUI is not mounted or has no node with the id.
    void checkRegion(const ui::Region& region) const;
    bool unmount(const ui::Gui& gui);
    [[nodiscard]] bool isMounted(const ui::Gui& gui) const;

    // Returns the mounted GUI at an address, such as the one the focus navigator names, or nothing when no mounted GUI lives there.
    [[nodiscard]] std::shared_ptr<ui::Gui> findMounted(const ui::Gui* gui) const;
    // Writes the mounted GUIs in the order they mounted into storage that the caller reuses.
    void collectMounted(std::vector<std::shared_ptr<ui::Gui>>& out) const;
    [[nodiscard]] std::size_t countMounted() const noexcept;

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
        ui::Theme::Bezier ease{.x1 = 0.2F, .y1 = 0.0F, .x2 = 0.0F, .y2 = 1.0F};
    };

    // The theme the app chose. While the system asks for higher contrast the UI draws the high contrast theme that the chosen theme names with the sounds of the chosen theme, while it asks for reduced transparency it draws the surfaces of the theme opaque, and while it forces its own colors it draws the color roles of the theme in those colors, so `getTheme` returns the theme the UI draws. Throws for a theme whose high contrast theme the UI does not know. The UI keeps the name that the app chose: once the last theme of that name leaves, it draws the theme `kDefaultTheme` and the log says which name is missing, and a theme that comes under the name shows again.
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

    // The filter that the pictures of components load with, the one of the theme or the filter of the app while the theme names none.
    [[nodiscard]] graphics::Texture::Filter getImageFilter() const noexcept;

    // The name of the theme that the UI starts with and draws in the place of one that left.
    static constexpr std::string_view kDefaultTheme = "dark";

    // Adds a theme under its name until its owner ends or the connection that it returns ends. The theme added last under a name answers, and the one before it answers again once that one leaves, those of the engine included, on the screen and for the nodes that name it. An owner holds one theme of a name, so another one of the same owner, or of none, takes the place of the one before it and a theme that an app builds again and again never piles up. The sounds of the theme start loading in the background.
    core::Connection addTheme(ui::Theme theme, core::Lifetime lifetime = {});

    // Returns the theme that answers a name, or null for a name that none does. It stays valid until the frame ends.
    [[nodiscard]] const ui::Theme* findTheme(std::string_view name) const;
    [[nodiscard]] std::vector<std::string> getThemes() const;

    // A theme that the UI holds, with the connection that takes it out.
    struct AddedTheme {
        std::shared_ptr<const ui::Theme> theme;
        core::Connection connection;
    };

    // Reads a theme from its JSON definition on top of the theme named `base` and adds it under an owner. It builds again once another theme answers the name of its base, such as after the file of the base changed, and keeps its look while none does. A theme with the name of its base starts from the one that it covers. The fonts of its `fontFiles` whose names no family of the app or the engine answers join the font library for as long as the UI holds the theme. Throws for a sound file that the package does not hold, and for a base that starts from a theme of this name itself.
    AddedTheme deriveTheme(core::Engine& engine, const core::JsonReader& definition, std::string_view base = kDefaultTheme, core::Lifetime lifetime = {});

    // Derives a theme as `deriveTheme` does and returns the connection that takes it out.
    core::Connection addTheme(core::Engine& engine, const core::JsonReader& definition, std::string_view base = kDefaultTheme, core::Lifetime lifetime = {});

    // Loads a theme file as the asset `theme` on top of the theme named `base`, which adds it, and keeps the asset, so the theme builds again whenever its file changes, until the owner ends or the connection that it returns ends. The theme stays while another call holds the same file on the same base.
    core::Connection loadTheme(core::Engine& engine, std::string_view path, std::string_view base = kDefaultTheme, core::Lifetime lifetime = {});

    // Adds the theme of a file as its asset loads, and again as its file changes, which only the asset type `theme` calls.
    void addThemeFile(core::Engine& engine, const std::shared_ptr<ui::Theme>& asset, const core::JsonReader& definition, std::string_view base);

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

    // Tell whether a layer of the interface uses the mouse of the app, a finger, the wheel or the keyboard, as the input router answers, which gameplay input then leaves alone. The mouse of the app is the finger that drives it while `input.touchAsMouse` makes one drive it, and a finger is the UI's when it landed on a touch control or pressed on the UI, until the frame after it lifts.
    [[nodiscard]] bool isUsingPointer() const;
    [[nodiscard]] bool isUsingPointer(std::uint64_t touchId) const;
    [[nodiscard]] bool isUsingWheel() const;
    [[nodiscard]] bool isUsingKeyboard() const;

    // Whether the interface covers a point of the design with what it drew in the last frame, wherever the pointers are, so a pick of the world behind it stays out of what the person cannot see. A play area shows the world of the app and covers nothing.
    [[nodiscard]] bool isCovering(math::Vec2 point) const;

  private:
    // The longest that the splash screen waits for the pictures of the GUIs, in seconds, after which a picture that is still on its way shows once it arrives.
    static constexpr double kPictureWait = 3.0;

    struct ShownFamily final {
        std::weak_ptr<text::FontFamily> family;
        std::uint64_t revision = 0;
    };

    // Loads the sounds of the UI read from changed files again.
    void reloadChangedFiles(std::span<const std::string> paths);

    // Whether the UI takes the next press of the back button, while a popup is open or the navigation can go back.
    [[nodiscard]] bool isTakingBack() const;

    // Whether the UI still moves, as `ui::Context::requestFrame` asks, a transition or a presentation of the navigation moves, the backend settles, or events of the GUIs and requests of the person wait for the next update.
    [[nodiscard]] bool isMoving() const;

    friend class ui::Navigation;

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
    [[nodiscard]] ui::Theme buildShownTheme();

    // The theme that the app chose, or the default theme while none answers its name.
    [[nodiscard]] const std::shared_ptr<const ui::Theme>& findChosenTheme() const;

    // The high contrast theme of the chosen theme while the system asks for higher contrast, or null.
    [[nodiscard]] std::shared_ptr<const ui::Theme> findVariantTheme() const;

    // Shows the theme that answers each name once themes came or left.
    void noticeThemes();

    // Puts a theme on the stack of its name, which `noticeThemes` then shows.
    [[nodiscard]] core::Connection placeTheme(const std::shared_ptr<const ui::Theme>& theme, core::Lifetime lifetime);

    // Reads a theme on top of another one and loads its images, fonts and sounds.
    [[nodiscard]] std::shared_ptr<const ui::Theme> buildTheme(core::Engine& engine, const core::JsonReader& definition, const ui::Theme& base);

    // Draws again what reads the values that differ between two themes, on the screen and on every surface.
    void changeTheme(const ui::Theme::Changes& changes);
    void showTheme(const ui::Theme::Changes& changes);
    void advanceThemeMotion(float delta);

    // The conditions of the system that the blocks of styles read: its colors, its accessibility settings, the pointer of its device and the platform.
    [[nodiscard]] static ui::StyleKey getSystemConditions(core::Engine& engine);
    [[nodiscard]] static ui::StyleKey getPlatformConditions(const platform::SystemInfo& info);
    void checkComponentStyles(const ui::Theme& theme) const;

    // Mounts the GUI of a screen in the area of a stack, or as the GUI of a presentation, which draws above every other GUI.
    void mountScreen(const ui::Screen& screen, const ui::Region* region);

    // Lays out the GUI of a screen in the area of another stack, such as when a split collapses.
    void moveScreen(const ui::Gui& gui, const ui::Region& region);

    // Throws for a GUI that cannot mount, and hands the events of a GUI that mounted to its listeners and tells that it mounted.
    void checkMountable(const std::shared_ptr<ui::Gui>& gui) const;
    void attach(const std::shared_ptr<ui::Gui>& gui);

    // Whether a GUI laid out in an earlier frame with every picture it shows, which the navigation waits for before a screen moves in.
    [[nodiscard]] bool isComplete(const ui::Gui& gui) const;

    // Performs an action that a screen reader asked of an element of the last frame, and hands the elements of this frame to the platform.
    void perform(const platform::Accessibility::Request& request);
    void publishAccessibility(core::Engine& engine);

    // Whether the frame still counts as incomplete for a picture of a GUI that is on its way.
    [[nodiscard]] bool isAwaitingPictures() noexcept;
    void publishNativeViews(core::Engine& engine);
    [[nodiscard]] math::Rect2D toFramebuffer(const graphics::Viewport& viewport, const math::Rect2D& rect) const;
    void deliverEvents();

    // Unmounts the GUIs whose owner ended, and the GUIs of the surfaces that ended, which leave the UI.
    void unmountEnded();
    void endGuis();
    void endSurfaces();

    // Visits the surfaces that are open as the walk starts, since the code of the app that a visit runs may open another one, which joins from the next walk on.
    void forEachSurface(core::FunctionRef<void(ui::SurfaceRunner&)> visit);
    [[nodiscard]] ui::SurfaceRunner& findRunner(const ui::Surface& surface) const;
    void receiveOutputInput(const platform::Event& input);
    void deliver(ui::Gui& gui, const ui::NodeEvent& event);
    void deliverAtOnce(ui::Gui& gui, const ui::NodeEvent& event);

    // Draws the GUIs and the layers of the current view through the host, and hands the game what the UI took of the input.
    void drawCurrent(core::Engine& engine, const core::SceneView* view);

    // Answers a read of a pixel of a picture from the pixels of the `image` asset that the app keeps, or reads it back from the texture that the UI draws.
    void readPixel(std::string_view path, int x, int y, ui::Context::PixelRead done, core::Lifetime lifetime);

    // Returns the commands of a draw list of a plugin, and throws `core::ContractError` with `HAYLEN_RESULT_UNSUPPORTED` in an app without the 2D graphics of the engine.
    [[nodiscard]] static std::shared_ptr<const haylen::graphics2d::DrawList2D> getDrawList(core::Engine& engine, HaylenHandle list);

    // Returns the embedded app of a number among those of the app, where an app without the plugin of embedded apps has none.
    [[nodiscard]] static std::shared_ptr<platform::EmbeddedRuntime> findRuntime(core::Engine& engine, std::uint64_t id);

    [[nodiscard]] input::ActionMap::Capture getCapture() const;

    // The context whose GUIs hear the keys: that of the surface that holds them, or that of the screen.
    [[nodiscard]] const ui::Context& getKeysContext() const noexcept;

    // Ends the presses of the fingers when the window turned, since what they held lies elsewhere from then on.
    void followTurn(math::Vec2 size);

    // Whether the focus or the navigation answers a press of a navigation action itself.
    [[nodiscard]] bool answers(ui::NavigationInput::Action action) const;
    static void addCapture(input::ActionMap::Capture& capture, const std::vector<input::ActionMap::Binding>& bindings);

    // Follows the families of the font library: the name that starts answering and the revision of the fonts of each family it shows, which reach the sources of the layout of the GUIs.
    void syncFonts(core::Engine& engine);

    // Tells the GUIs to measure again when what their nodes show changed size: a picture that arrived, a named image that changed or a font family that found a face.
    void noticeLayoutSources();

    std::unique_ptr<ui::ComponentRegistry> components;
    ui::DragSession drag;
    ui::GuiInspector inspector;
    ui::Panes panes;
    ui::ItemStack items;
    ui::FocusNavigator focus{drag, panes, items};
    ui::NavigationInput navigationInput;
    std::unique_ptr<ui::Navigation> navigation;

    // The system back that the focus handed to the navigation, which the next update takes, what draws around presentations and follows their gestures, what draws the handles of touch editing over the GUIs and what draws the messages above everything.
    bool backRequested = false;
    std::unique_ptr<ui::PresentationView> presentationView;
    std::unique_ptr<ui::EdgeBackView> edgeBackView;
    std::unique_ptr<ui::TextHandlesView> textHandlesView;
    std::unique_ptr<ui::TextEditMenuView> textEditMenuView;
    std::unique_ptr<ui::MessageView> messageView;

    ui::LayerStack layers;
    ui::AccessibilityProviders accessibilityProviders;
    ui::LanguageProviders languageProviders;
    ui::InputRouter router{layers};
    std::shared_ptr<ui::GuiLayer> guiLayer;
    std::unique_ptr<ui::FileDrag> fileDrag;
    std::shared_ptr<ui::DebugLayer> debugLayer;

    // The backend of the layer of the GUIs, while the plugin runs.
    std::unique_ptr<ui::Backend> backend;
    std::unique_ptr<ui::Context> context;
    // The native views of the platform, the compositor of the views of the window and the counter that numbers the views of every surface too.
    platform::NativeViewsClient nativeViewsService;
    std::unique_ptr<ui::NativeViewCompositor> nativeViews;
    std::uint64_t nativeViewNumbers = 1;
    core::LifetimeSource engineThemes;
    core::NamedStack<std::shared_ptr<const ui::Theme>> themes;
    std::optional<std::uint64_t> themesRevision;
    std::unique_ptr<ui::DerivedThemes> derivedThemes;
    std::unique_ptr<ui::ThemeFiles> themeFiles;
    std::unique_ptr<ui::ThemeFonts> themeFonts;

    // The theme that each name last answered with, where a name whose themes left holds the default theme, which tells what changes for the nodes that name it.
    std::map<std::string, std::shared_ptr<const ui::Theme>, std::less<>> answeredThemes;

    // The themes that gave their place in this frame, which what draws may still read.
    std::vector<std::shared_ptr<const ui::Theme>> replacedThemes;
    std::string themeName{kDefaultTheme};
    bool themeMissing = false;

    // The chosen theme and its high contrast theme that the theme on screen was built from.
    std::shared_ptr<const ui::Theme> builtTheme;
    std::shared_ptr<const ui::Theme> builtVariant;
    ui::Theme shownTheme = ui::Theme::dark();
    bool shownHighContrast = false;
    bool shownOpaque = false;
    std::optional<platform::SystemColors> shownForcedColors;
    bool motionReduced = false;
    std::optional<ThemeMotion> themeMotion;
    std::optional<float> textScale;
    std::optional<platform::SystemColors> forcedColors;
    std::unique_ptr<ui::GuiHost> host;

    // Every GUI that the UI made and that something still holds, which end when the UI stops.
    core::LiveObjects<ui::Gui> guis;

    // The surfaces of the UI with the sources of the pictures, fonts and sounds that their contexts share with the context of the screen, the surface that holds the keys, and the navigation that the screen reads while a surface holds them.
    ui::Context::Sources contextSources;
    std::vector<std::unique_ptr<ui::SurfaceRunner>> surfaces;
    ui::SurfaceRunner* focusedSurface = nullptr;
    ui::NavigationInput idleNavigation;

    // The GUIs whose events the update delivers and the GUIs whose owner ended, kept between frames so they allocate nothing.
    std::vector<std::shared_ptr<ui::Gui>> delivering;
    std::vector<std::shared_ptr<ui::Gui>> ended;
    std::vector<platform::Accessibility::Request> accessibilityRequests;
    std::optional<std::uint64_t> mirrorTexts;
    std::unique_ptr<ui::ImageLibrary> images;
    std::unique_ptr<ui::SoundLibrary> sounds;
    std::unique_ptr<ui::PixelReads> pixelReads;
    std::unique_ptr<ui::VideoLibrary> videos;

    // The family of each name of the font library as the UI last saw it with the revision of its fonts, and the revision of the library then.
    std::map<std::string, ShownFamily, std::less<>> shownFamilies;
    std::optional<std::uint64_t> libraryRevision;

    // Counts every change of the fonts that the GUIs show, which only grows, while the revisions of the families start again with each new family.
    std::uint64_t fontChanges = 0;
    std::uint64_t systemFontsRevision = 0;
    std::uint64_t layoutSources = 0;
    double elapsed = 0.0;

    // When the frames began to wait for the pictures of the GUIs, until one waits for none.
    std::optional<double> awaitedSince;
    text::Direction direction = text::Direction::LeftToRight;
    bool safeAreaVisible = false;
    ui::Scaling scaling;
    bool landscape = false;
    bool drawBegun = false;
    bool currentDrawn = false;
    core::Engine* owner = nullptr;
    core::Lifetime pluginLifetime;
    core::ConnectionScope listeners;
};

} // namespace haylen::ui
