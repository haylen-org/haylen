#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "haylen/core/Lifetime.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/NativeViewsClient.hpp"
#include "haylen/platform/TextCurve.hpp"
#include "haylen/text/Direction.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/NavigationInput.hpp"
#include "haylen/ui/Surface.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/input/InputRouter.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "haylen/ui/layers/GuiLayer.hpp"
#include "haylen/ui/layers/LayerStack.hpp"
#include "haylen/ui/layout/LayoutEnvironment.hpp"
#include "haylen/ui/paint/Panes.hpp"
#include "haylen/ui/style/StyleKey.hpp"
#include "ui/GuiHost.hpp"
#include "ui/editing/TextEditMenuView.hpp"
#include "ui/editing/TextHandlesView.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics2d {
class Renderer2D;
}

namespace haylen::ui {

class AccessibilityTree;
class ComponentRegistry;
class DragSession;
class GuiInspector;
class ImageLibrary;
class NativeViewCompositor;

// Runs the frames of the UI on one surface, with a backend, a context, a focus navigator, a layer of GUIs, an input router and the views of touch editing of its own, so the GUIs of the surface lay out in its area, keep their own focus and hear the pointers of the surface alone, while they share the theme, the pictures, the fonts and the drag of the UI.
class SurfaceRunner final {
  public:
    // What the UI shares with every surface in a frame: its real time, the navigation of the player while the surface holds the keys, and the look and text of the UI.
    struct Frame {
        float delta = 0.0F;
        double elapsed = 0.0;
        const NavigationInput& navigation;
        const platform::TextCurve& textCurve;
        StyleKey conditions;
        text::Direction direction = text::Direction::LeftToRight;
        std::string_view language;
        GuiLayer::Settings gestures{};

        // The points of the smallest control for a finger that the system asks for.
        float touchTarget = 0.0F;
    };

    // The native views of the platform, which the GUIs of the surface show in the window of its output or as pictures in its render target, and the counter that numbers every view of the UI.
    struct Views {
        platform::NativeViewsClient service;
        std::uint64_t& numbers;
    };

    SurfaceRunner(core::Engine& engine, std::shared_ptr<Surface> shown, core::Lifetime lifetime, DragSession& drag, GuiInspector& inspector, const Context::Sources& sources, const Theme& theme, Views views);
    ~SurfaceRunner();

    SurfaceRunner(const SurfaceRunner&) = delete;
    SurfaceRunner& operator=(const SurfaceRunner&) = delete;

    [[nodiscard]] const std::shared_ptr<Surface>& getSurface() const noexcept {
        return surface;
    }

    // Whether the surface ended, as the app closed it or its owner ended.
    [[nodiscard]] bool isEnded() const noexcept {
        return surface->isClosed() || lifetime.isEnded();
    }

    // Whether the surface draws in the frame, which one that nobody sees or whose output does not show leaves out.
    [[nodiscard]] bool isDrawing() const noexcept {
        return drawing;
    }

    [[nodiscard]] Context& getContext() noexcept {
        return *context;
    }
    [[nodiscard]] FocusNavigator& getFocus() noexcept {
        return focus;
    }
    [[nodiscard]] const GuiLayer& getGuiLayer() const noexcept {
        return *guiLayer;
    }

    // Keeps a key, a character or an edit of text while the surface holds the keys, and the pointer over the window of its output in the points of the output.
    void queue(const platform::Event& input);
    void queuePointer(const platform::Event& input);

    // Hands the surface the input that arrived since the last frame: the queued events and the pointers that the app handed it.
    void handleInput();

    // Hands the GUIs a pointer in the UI units of the surface at once and returns whether they take it.
    bool handlePointer(const PointerEvent& event);

    // Starts the frame of the surface, whose focus follows the navigation of the player while the surface holds the keys.
    void beginFrame(core::Engine& engine, const Frame& frame, bool holdsKeys);

    // Lays out again, before the scenes update, the GUIs of the surface that drew in the last frame once its size or what their nodes read changed.
    void layoutAhead(const GuiHost& host, ImageLibrary& images);

    // Starts the elements of screen readers of the frame, which forgets those of the last one, so the actions of screen readers reach the surface before. A surface that is no decoration builds them: a surface of a render target while `describing` the screen, and a surface of an output while the platform wants the tree of the output.
    void beginTree(bool describing);

    // Lays out and draws the GUIs of the surface in the order of their layers into its target, and places their native views once every GUI drew. A surface of an output that does not show draws nothing.
    void draw(const GuiHost& host, ImageLibrary& images, graphics2d::Renderer2D& renderer);

    // Performs an action of a screen reader on an element of the last frame of the surface, and returns whether the surface holds the element.
    bool perform(const platform::Accessibility::Request& request);

    // Empties the tree of the GUIs on the output of the surface, which screen readers then no longer find in its window, once the surface ended.
    void endTree();

    // Adds the elements of the last frame of a surface of a render target to the tree of the screen, at the places where the app shows the target on the screen, while it shows there.
    void showOnScreen(AccessibilityTree& screen, const Backend& screenBackend) const;

    void showTheme(const Theme& theme, const Theme::Changes& changes, ComponentRegistry& components);

    [[nodiscard]] bool isMoving() const;
    [[nodiscard]] bool isUsingKeyboard() const;

    // Lets go of every pointer and key and of the focus of a GUI that leaves the surface.
    void forget(const Gui& gui);

  private:
    // How many stretches of an edge of a box a surface that shows on a curve maps onto the screen.
    static constexpr int kMapSteps = 8;

    void collectGuis(const GuiHost& host);
    [[nodiscard]] math::Rect2D getArea(const Gui& gui) const;
    [[nodiscard]] std::optional<math::Rect2D> mapBox(const math::Rect2D& box, const Backend& screenBackend) const;

    // The pane of the GUIs of a surface.
    static constexpr Panes::Id kGuisPane = Panes::makeId("surface");

    // Hands the platform the tree of the GUIs on the output in the pixels of its target, which are the UI units of the surface times its scale.
    void publishTree();

    // The viewport of the surface maps its pixels onto itself, so the backend takes the scale of the surface as the design units of one UI unit.
    void updateViewport();

    std::shared_ptr<Surface> surface;
    core::Lifetime lifetime;
    platform::Accessibility& accessibility;
    Panes panes;
    ItemStack items;
    Backend backend;
    FocusNavigator focus;
    std::shared_ptr<GuiLayer> guiLayer;
    LayerStack layers;
    InputRouter router;
    std::unique_ptr<Context> context;
    std::unique_ptr<NativeViewCompositor> nativeViews;
    std::unique_ptr<TextHandlesView> textHandlesView;
    std::unique_ptr<TextEditMenuView> textEditMenuView;
    graphics::Viewport viewport;
    NavigationInput idle;

    // The pointers that the app handed the surface and the GUIs that draw in a frame, kept between frames so they allocate nothing, and the real time of the UI in the last frame, which the pointers carry.
    std::vector<PointerEvent> pointers;
    std::vector<std::shared_ptr<const GuiHost::Mounted>> drawn;
    std::optional<LayoutEnvironment> environment;
    double elapsed = 0.0;
    bool drawing = false;
    bool keys = false;
    std::optional<std::uint32_t> publishedOutput;
};

} // namespace haylen::ui
