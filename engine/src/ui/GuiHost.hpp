#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "haylen/core/Lifetime.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/GuiAnchor.hpp"
#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/Region.hpp"
#include "haylen/ui/Transform.hpp"
#include "haylen/ui/layout/LayoutEnvironment.hpp"
#include "haylen/ui/paint/Panes.hpp"

namespace haylen::core {
class Engine;
class Scene;
struct SceneView;
} // namespace haylen::core

namespace haylen::ui {

class AccessibilityProviders;
class Backend;
class Context;
class DebugLayer;
class EdgeBackView;
class FocusNavigator;
class GuiLayer;
class ImageLibrary;
class LayerStack;
class MessageView;
class Painter;
class Presentation;
class PresentationView;
class Screen;
class Surface;
class TextEditMenuView;
class TextHandlesView;

// Holds the GUIs that the UI mounted and draws them in every view of a frame: the GUIs of the scenes of the view and the GUIs of no scene in layer order, the screens of the navigation where their looks place them, the presentations over what draws around them, the anchored GUIs where their anchors put them, the GUIs under a modal presentation without input, the messages and the GUIs of the debug tools on top, and then every layer of the UI from the bottom. It tells the layer of the GUIs what it drew, so the input of the next frame finds it.
class GuiHost final {
  public:
    // The layer of the GUIs of presentations, above every GUI of the app.
    static constexpr int kPresentationLayer = std::numeric_limits<int>::max();

    // The panes of the GUIs: the GUIs of the app with the presentations, messages and handles of touch editing over them, the GUIs under a modal presentation, the GUIs of a view that leaves through a transition, the GUIs of no scene above a transition and the GUIs of the debug tools around their windows.
    static constexpr Panes::Id kGuisPane = Panes::makeId("guis");
    static constexpr Panes::Id kUnderPane = Panes::makeId("under");
    static constexpr Panes::Id kLeavingPane = Panes::makeId("leaving");
    static constexpr Panes::Id kAbovePane = Panes::makeId("above");
    static constexpr Panes::Id kDebugPane = Panes::makeId("debug");
    static constexpr Panes::Id kSafeAreaPane = Panes::makeId("safe-area");

    // A mounted GUI, with the owner whose end unmounts it, the scene it belongs to, its layer and the order it mounted in.
    struct Mounted {
        std::shared_ptr<Gui> gui;
        core::Lifetime lifetime{};
        std::weak_ptr<const core::Scene> scene{};
        bool scened = false;
        int layer = 0;
        std::uint64_t order = 0;

        // The screen whose GUI this is, which the navigation mounts and places.
        const Screen* screen = nullptr;

        // The GUI and the node of a region, and the place in the drawing order, which a GUI of a region takes from the GUI of its region.
        std::weak_ptr<Gui> host{};
        std::string hostNode{};
        int drawLayer = 0;
        std::uint64_t drawOrder = 0;
        // The surface that a GUI of a surface draws on, which draws it in place of the screen.
        const Surface* surface = nullptr;
    };

    // What the host draws with, which the UI owns and which outlives the host.
    struct Parts {
        Context& context;
        Backend& backend;
        FocusNavigator& focus;
        Navigation& navigation;
        ImageLibrary& images;
        PresentationView& presentationView;
        EdgeBackView& edgeBackView;
        TextHandlesView& textHandlesView;
        TextEditMenuView& textEditMenuView;
        MessageView& messageView;
        LayerStack& layers;
        AccessibilityProviders& accessibilityProviders;
        GuiLayer& guiLayer;
        DebugLayer& debugLayer;
    };

    explicit GuiHost(const Parts& parts);

    // Adds a GUI that is not mounted after the GUIs mounted before it. A GUI of no region takes its own place in the drawing order, and the GUI of a presentation draws above every other GUI.
    void add(Mounted entry);

    // Takes a mounted GUI out and returns it, or returns nothing for a GUI that is not mounted. Throws `std::logic_error` for a GUI whose collections bind cells or whose composite nodes make their children.
    std::shared_ptr<Gui> remove(const Gui& gui);

    // Lays out the GUI of a screen in the area of another region, such as when a split collapses.
    void moveScreen(const Gui& gui, const Region& region);

    // Returns the mounted GUI of a region. Throws `std::invalid_argument` for a region whose GUI is not mounted or has no node with the id.
    [[nodiscard]] const Mounted& findRegionHost(const Region& region) const;
    [[nodiscard]] bool isMounted(const Gui& gui) const;

    // The outermost GUI whose regions show a GUI, or the GUI itself when it lies in no region.
    [[nodiscard]] const Gui* findFrame(const Gui& gui) const;

    // Whether a GUI is mounted on the surface, and the surface a mounted GUI is on, or null for a GUI of the screen.
    [[nodiscard]] bool hasGuis(const Surface& surface) const;
    [[nodiscard]] const Surface* findSurface(const Gui& gui) const;
    [[nodiscard]] std::shared_ptr<Gui> findMounted(const Gui* gui) const;
    [[nodiscard]] std::span<const std::shared_ptr<Mounted>> getGuis() const noexcept {
        return guis;
    }

    // Starts a frame, in which no GUI appeared yet.
    void beginFrame() noexcept {
        appeared = false;
    }

    // Lays out again, before the scenes update, the GUIs of the screen that drew in the last frame once the screen or what their nodes read changed, so an app reads the bounds of this frame. Anchored GUIs wait for their anchors, which place them as they draw.
    void layoutAhead();

    // Starts the drawing of the frame, once before its first view, and lets the collections of the GUIs bind their cells, where Lua may run.
    void beginDraw();

    // Draws the GUIs of a view that leaves through a transition into the image of its view, the GUIs of the scenes that a loading view covers, before it draws, and the GUIs of the current view, which ends the drawing of the frame and draws every layer of the UI.
    void drawLeaving(core::Engine& engine, const core::SceneView& view);
    void drawCovered(core::Engine& engine, const core::SceneView& view);
    void drawCurrent(core::Engine& engine, const core::SceneView* view, bool safeAreaVisible);

    // Whether a GUI appeared in the frame, which then is incomplete, and whether a GUI laid out in an earlier frame with every picture it shows, which the navigation waits for before a screen moves in.
    [[nodiscard]] bool hasAppeared() const noexcept {
        return appeared;
    }
    [[nodiscard]] bool isComplete(const Gui& gui) const;

  private:
    // The size of the text of the insets that the safe area overlay shows.
    static constexpr float kSafeAreaLabelSize = 24.0F;
    static constexpr float kSafeAreaLineWidth = 3.0F;

    // The radius of the dot at the end of a leader of an anchored GUI, as a share of the width of its line.
    static constexpr float kLeaderDotScale = 1.75F;

    void collectGuis(core::Engine& engine, const core::SceneView* view, bool freeGuis);
    void prepareGuis();

    void layoutAhead(const Mounted& entry);

    void drawGuis(std::size_t first, std::size_t last, bool inert);
    [[nodiscard]] std::size_t countUnderPresentation() const;
    void drawUnder(core::Engine& engine, std::size_t count);
    void drawAbove(core::Engine& engine);

    // Tells the native views of the GUIs that draw next which view of the scenes shows them, or none for GUIs that draw straight onto the screen.
    void followScenes(const core::SceneView* view);
    void drawGui(const Mounted& entry, bool inert);
    void drawPresented(const Mounted& entry, Presentation& presentation, const Navigation::Look& look, bool inert);
    void drawScreenGui(const Mounted& entry, const Navigation::Look& look, const math::Rect2D& area, const Transform& pose, const std::optional<math::Rect2D>& clip, float lift, bool inert);
    void drawAnchored(const Mounted& entry, bool inert);
    void drawLeader(const GuiAnchor::Leader& leader, math::Vec2 pivot, const std::optional<math::Rect2D>& clip, float opacity);
    void drawDebugWindows();
    void drawDebugGuis(const std::vector<std::shared_ptr<Gui>>& tools, const math::Rect2D& safe);
    void drawSafeArea();
    void drawSafeAreaLabel(Painter& painter, const math::Rect2D& display, const math::Rect2D& safe, math::Color color);
    [[nodiscard]] std::optional<math::Rect2D> findArea(const Mounted& entry) const;

    // The part of the area of a GUI of a region that shows, when an area that scrolls around the node of its region, or around a region further out, cuts it, or nothing for an area that shows whole.
    [[nodiscard]] std::optional<math::Rect2D> findAreaClip(const Mounted& entry) const;
    [[nodiscard]] math::Rect2D getMessageArea() const;

    Context& context;
    Backend& backend;
    FocusNavigator& focus;
    Navigation& navigation;
    ImageLibrary& images;
    PresentationView& presentationView;
    EdgeBackView& edgeBackView;
    TextHandlesView& textHandlesView;
    TextEditMenuView& textEditMenuView;
    MessageView& messageView;
    LayerStack& layers;
    AccessibilityProviders& accessibilityProviders;
    GuiLayer& guiLayer;
    DebugLayer& debugLayer;
    std::vector<std::shared_ptr<Mounted>> guis;
    std::uint64_t nextOrder = 0;

    // The GUIs that a view draws and those that drew in the frame, kept between frames so they allocate nothing.
    std::vector<std::shared_ptr<const Mounted>> drawnGuis;
    std::vector<const Gui*> shownGuis;

    // The GUIs that asked for a picture that had nothing to draw yet when they last drew, which a change of the navigation waits for.
    std::vector<const Gui*> waitingGuis;

    // The GUIs that asked for such a picture as they laid out ahead of the frame, which join the others once it draws.
    std::vector<const Gui*> waitingAhead;
    std::vector<std::shared_ptr<Gui>> preparing;
    std::vector<std::shared_ptr<const Mounted>> laying;
    std::optional<LayoutEnvironment> environment;
    bool appeared = false;
};

} // namespace haylen::ui
