#include "ui/GuiHost.hpp"

#include <algorithm>
#include <format>
#include <iterator>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>

#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/SceneView.hpp"
#include "haylen/ui/AnchoredLayout.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/ImageLibrary.hpp"
#include "haylen/ui/NavigationStack.hpp"
#include "haylen/ui/Presentation.hpp"
#include "haylen/ui/PresentationStyle.hpp"
#include "haylen/ui/Screen.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/Transform.hpp"
#include "haylen/ui/accessibility/AccessibilityProviders.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/layers/GuiLayer.hpp"
#include "haylen/ui/layers/LayerStack.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "haylen/ui/paint/Panes.hpp"
#include "ui/ClearScope.hpp"
#include "ui/EdgeBackView.hpp"
#include "ui/MessageView.hpp"
#include "ui/PresentationView.hpp"
#include "ui/Typography.hpp"
#include "ui/editing/TextEditMenuView.hpp"
#include "ui/editing/TextHandlesView.hpp"
#include "ui/layers/DebugLayer.hpp"
#include "ui/native/NativeViewCompositor.hpp"

namespace haylen::ui {

GuiHost::GuiHost(const Parts& parts) : context(parts.context), backend(parts.backend), focus(parts.focus), navigation(parts.navigation), images(parts.images), presentationView(parts.presentationView), edgeBackView(parts.edgeBackView), textHandlesView(parts.textHandlesView), textEditMenuView(parts.textEditMenuView), messageView(parts.messageView), layers(parts.layers), accessibilityProviders(parts.accessibilityProviders), guiLayer(parts.guiLayer), debugLayer(parts.debugLayer) {}

void GuiHost::add(Mounted entry) {
    entry.order = nextOrder++;
    if (entry.hostNode.empty()) {
        entry.drawOrder = entry.order;
        entry.drawLayer = entry.screen != nullptr ? kPresentationLayer : entry.layer;
    }

    guis.push_back(std::make_shared<Mounted>(std::move(entry)));
}

std::shared_ptr<Gui> GuiHost::remove(const Gui& gui) {
    const auto found = std::ranges::find_if(guis, [&](const std::shared_ptr<Mounted>& entry) { return entry->gui.get() == &gui; });
    if (found == guis.end()) {
        return nullptr;
    }

    gui.checkNotWalked();
    std::shared_ptr<Gui> removed = (*found)->gui;
    guis.erase(found);
    images.forget(*removed);
    return removed;
}

void GuiHost::moveScreen(const Gui& gui, const Region& region) {
    const Mounted host = findRegionHost(region);
    const auto found = std::ranges::find_if(guis, [&](const std::shared_ptr<Mounted>& entry) { return entry->gui.get() == &gui; });
    if (found == guis.end()) {
        return;
    }

    Mounted& moved = **found;
    moved.scene = host.scene;
    moved.scened = host.scened;
    moved.host = region.gui;
    moved.hostNode = region.node;
    moved.drawLayer = host.drawLayer;
    moved.drawOrder = host.drawOrder;
}

// A composite node that makes its children may run a script that unmounts another GUI, so the pass walks a copy and skips GUIs that are gone.
void GuiHost::layoutAhead() {
    const LayoutEnvironment now = LayoutEnvironment::read(context);
    if (std::exchange(environment, now) == now) {
        return;
    }

    const ClearScope scope(laying);
    laying.assign(guis.begin(), guis.end());
    for (const std::shared_ptr<const Mounted>& entry : laying) {
        layoutAhead(*entry);
    }
}

// The GUI of a region lays out after the GUI around it, whose node gives it the area.
void GuiHost::layoutAhead(const Mounted& entry) {
    Gui& gui = *entry.gui;
    if (entry.surface != nullptr || !isMounted(gui) || gui.getAnchor() || !gui.isVisible()) {
        return;
    }

    if (const std::shared_ptr<Gui> host = entry.host.lock()) {
        const auto around = std::ranges::find(laying, host, [](const std::shared_ptr<const Mounted>& mounted) { return mounted->gui; });
        if (around != laying.end()) {
            layoutAhead(**around);
        }
    }

    const Navigation::Look look = entry.screen != nullptr ? navigation.getLook(*entry.screen) : Navigation::Look{.shown = true};
    if (!look.shown) {
        return;
    }

    gui.takeChanges();
    const std::uint64_t waitsBefore = images.getWaits();
    const std::shared_ptr<Presentation> presentation = entry.screen != nullptr ? entry.screen->getPresentation() : nullptr;
    if (presentation) {
        const PresentationStyle::Layout layout = presentation->getLayout(presentationView.prepare(*presentation, gui));
        gui.layoutAhead(context, layout.area, presentationView.getPose(layout, look));
    } else if (const std::optional<math::Rect2D> area = findArea(entry)) {
        gui.layoutAhead(context, *area, look.pose(area->width, backend.getDisplayRect().getBottom() - area->y, context.isRightToLeft()));
    }

    if (images.keepsWaiting(gui, waitsBefore)) {
        waitingAhead.push_back(&gui);
    }
}

void GuiHost::beginDraw() {
    shownGuis.clear();
    guiLayer.beginShowing();
    waitingGuis.swap(waitingAhead);
    waitingAhead.clear();
    prepareGuis();
    focus.beginDraw();
}

// Collects the GUIs a view draws in layer order, into storage every frame reuses: those of the scenes of the view, when there is one, and those of no scene when the caller asks for them. A scene in the current view and in a leaving view, such as one under a transparent scene pushed through an effect that shows both, keeps its GUIs in the current view. A GUI of a region draws right after the GUI of its region, which lays out the area first. The anchored GUIs of a layer learn where their anchors put them and draw under the other GUIs of the layer, the farthest first, so a nearer label covers a farther one and takes the pointer over it.
void GuiHost::collectGuis(core::Engine& engine, const core::SceneView* view, bool freeGuis) {
    const core::SceneView* current = nullptr;
    if (view != nullptr && !view->current) {
        const std::vector<core::SceneView>& views = engine.getService<core::SceneManager>().getViews();
        const auto found = std::ranges::find_if(views, &core::SceneView::current);
        current = found != views.end() ? &*found : nullptr;
    }

    // clang-format off
    const auto shows = [](const core::SceneView* candidate, const core::Scene* scene) {
        return candidate != nullptr && std::ranges::any_of(candidate->scenes, [scene](const std::shared_ptr<core::Scene>& shown) { return shown.get() == scene; });
    };
    // clang-format on

    drawnGuis.clear();
    for (const std::shared_ptr<Mounted>& entry : guis) {
        if (entry->surface != nullptr) {
            continue;
        }

        if (!entry->scened) {
            if (freeGuis) {
                drawnGuis.push_back(entry);
            }

            continue;
        }

        const std::shared_ptr<const core::Scene> scene = entry->scene.lock();
        if (scene && shows(view, scene.get()) && !shows(current, scene.get())) {
            drawnGuis.push_back(entry);
        }
    }

    const GuiAnchor::Frame frame{.display = backend.getDisplayRect(), .safe = backend.getSafeRect(), .number = context.getFrame(), .seconds = context.getDeltaSeconds()};
    for (const std::shared_ptr<const Mounted>& entry : drawnGuis) {
        if (entry->gui->getAnchor()) {
            entry->gui->locate(frame);
        }
    }

    // clang-format off
    std::ranges::sort(drawnGuis, [](const std::shared_ptr<const Mounted>& lhs, const std::shared_ptr<const Mounted>& rhs) {
        const bool lhsRegion = lhs->gui->getPlacement() == Placement::Region;
        const bool rhsRegion = rhs->gui->getPlacement() == Placement::Region;
        const bool lhsPlaced = lhs->gui->getAnchor() == nullptr;
        const bool rhsPlaced = rhs->gui->getAnchor() == nullptr;
        const std::uint64_t lhsOrder = lhsPlaced ? lhs->drawOrder : 0;
        const std::uint64_t rhsOrder = rhsPlaced ? rhs->drawOrder : 0;
        const float lhsNearness = lhsPlaced ? 0.0F : -lhs->gui->getSpot().distance;
        const float rhsNearness = rhsPlaced ? 0.0F : -rhs->gui->getSpot().distance;
        return std::tie(lhs->drawLayer, lhsPlaced, lhsOrder, lhsNearness, lhsRegion, lhs->order) < std::tie(rhs->drawLayer, rhsPlaced, rhsOrder, rhsNearness, rhsRegion, rhs->order);
    });
    // clang-format on
}

// The area of a GUI of a region is where the node of its region drew in this frame or the last one, so it follows the GUI of its region in the frame that GUI changes, and it has none while that GUI is gone, hidden or no longer draws the node. Areas leave out the keyboard lift, which moves what the GUIs draw and never where they lay out.
std::optional<math::Rect2D> GuiHost::findArea(const Mounted& entry) const {
    if (entry.gui->getPlacement() == Placement::Safe) {
        return backend.getSafeRect();
    }

    if (entry.gui->getPlacement() == Placement::Screen) {
        return backend.getDisplayRect();
    }

    const std::shared_ptr<Gui> host = entry.host.lock();
    if (!host || !host->isVisible() || !isMounted(*host)) {
        return std::nullopt;
    }

    const Component* node = host->find(entry.hostNode);
    if (node == nullptr || node->getDrawnFrame() + 1 < context.getFrame() || node->getBounds().isEmpty()) {
        return std::nullopt;
    }

    return node->getUnliftedBounds();
}

// The clips of the GUI of the region come from what it drew, which the keyboard lift moved, while the area of a region leaves the lift out.
std::optional<math::Rect2D> GuiHost::findAreaClip(const Mounted& entry) const {
    const std::shared_ptr<Gui> host = entry.gui->getPlacement() == Placement::Region ? entry.host.lock() : nullptr;
    const Component* node = host ? host->find(entry.hostNode) : nullptr;
    const auto found = std::ranges::find(guis, host, [](const std::shared_ptr<Mounted>& mounted) { return mounted->gui; });
    if (node == nullptr || found == guis.end()) {
        return std::nullopt;
    }

    std::optional<math::Rect2D> clip = findAreaClip(**found);
    const DisplayList& drawn = host->getDisplayList();
    for (const DisplayList::Entry& listed : drawn.getEntries()) {
        if (listed.node != node->getHandle() || listed.part != 0) {
            continue;
        }

        const math::Rect2D shown = drawn.getShownRect(listed);
        if (shown != listed.rect) {
            const math::Rect2D resting = shown.translated(node->getUnliftedBounds().getMin() - listed.rect.getMin());
            clip = clip ? clip->intersection(resting) : resting;
        }

        break;
    }

    return clip;
}

// Collections bind their cells and run their binders before anything draws, where Lua may run. A binder may unmount other GUIs, so the pass walks a copy and skips GUIs that are gone.
void GuiHost::prepareGuis() {
    preparing.clear();
    for (const std::shared_ptr<Mounted>& entry : guis) {
        if (entry->surface == nullptr) {
            preparing.push_back(entry->gui);
        }
    }

    for (const std::shared_ptr<Gui>& gui : preparing) {
        if (gui->isVisible() && isMounted(*gui)) {
            gui->prepare(context);
        }
    }

    preparing.clear();
}

// Every GUI moves up together while the on-screen keyboard would cover the focused text field. A component that paints may run a script that unmounts another GUI, which then no longer draws.
void GuiHost::drawGuis(std::size_t first, std::size_t last, bool inert) {
    for (std::size_t index = first; index < last; ++index) {
        const Mounted& entry = *drawnGuis[index];
        if (isMounted(*entry.gui)) {
            drawGui(entry, inert);
        }
    }
}

// The GUIs that collect before the GUI of the topmost presentation lie under it, or none while no presentation shows.
std::size_t GuiHost::countUnderPresentation() const {
    const Presentation* top = navigation.getTopModal();
    if (top == nullptr) {
        return 0;
    }

    const auto found = std::ranges::find(drawnGuis, top->getScreen()->getGui().get(), [](const std::shared_ptr<const Mounted>& entry) { return entry->gui.get(); });
    return static_cast<std::size_t>(std::distance(drawnGuis.begin(), found));
}

// The GUI of a screen draws where the look of its screen places it, cut to its area while it moves, and without input while its transition plays. The GUI of a presentation draws over its backdrop and surface, and a sheet that is not modal draws in a pane of its own above the GUIs of the app, so it takes the pointer over its surface while they keep theirs.
void GuiHost::drawGui(const Mounted& entry, bool inert) {
    Navigation::Look look{.shown = true};
    std::shared_ptr<Presentation> presentation;
    if (entry.screen != nullptr) {
        look = navigation.getLook(*entry.screen);
        presentation = entry.screen->getPresentation();
    }

    if (!look.shown) {
        return;
    }

    if (presentation) {
        drawPresented(entry, *presentation, look, inert);
        return;
    }

    if (entry.screen == nullptr && entry.gui->getAnchor()) {
        drawAnchored(entry, inert);
        return;
    }

    const std::optional<math::Rect2D> area = findArea(entry);
    if (!area) {
        return;
    }

    // A screen moves across the width of its area and down by the room under the top of its area, and it draws cut to its area while it moves or scales, and to what the areas that scroll around its region show of it.
    const math::Rect2D display = backend.getDisplayRect();
    const Transform pose = look.pose(area->width, display.getBottom() - area->y, context.isRightToLeft());
    const bool moved = pose.offset != math::Vec2{} || pose.scale != math::Vec2{1.0F, 1.0F};
    std::optional<math::Rect2D> clip = findAreaClip(entry);
    if (moved) {
        clip = clip ? clip->intersection(*area) : *area;
    }

    drawScreenGui(entry, look, *area, pose, clip, backend.getKeyboardOffset(), inert);

    // The edge lies over the screen that a finger takes back, also while the finger holds it on its way.
    const std::shared_ptr<NavigationStack> stack = entry.screen != nullptr && !inert ? entry.screen->getStack() : nullptr;
    if (stack && stack->getTop().get() == entry.screen) {
        edgeBackView.show(*stack, area->translated({0.0F, -backend.getKeyboardOffset()}));
    }
}

// An anchored GUI draws at the size it measures where its anchor put it in this frame, scaled around its pivot, faded by its spot and cut to the area of its viewer, with the arrow toward its point while it slides along the edge of the safe area, and nothing, its leader and its arrow included, while it or its anchor hides.
void GuiHost::drawAnchored(const Mounted& entry, bool inert) {
    if (!entry.gui->isVisible()) {
        return;
    }

    const GuiAnchor::Spot& spot = entry.gui->getSpot();
    if (spot.moving) {
        context.requestFrame();
    }

    if (!spot.visible || spot.opacity <= 0.0F || spot.scale <= 0.0F) {
        return;
    }

    const math::Vec2 size = entry.gui->measure(context, backend.getDisplayRect().width);
    const AnchoredLayout::Result placed = AnchoredLayout::place(spot, size, backend.getSafeRect());
    const math::Rect2D area{placed.pivot.x - spot.pivot.x * size.x, placed.pivot.y - spot.pivot.y * size.y, size.x, size.y};
    // The leader draws before the scale of the GUI, which shrinks the GUI around its pivot and would pull the end of the leader off the point it names.
    const std::optional<math::Rect2D> clip = spot.area.isEmpty() ? std::nullopt : std::optional<math::Rect2D>{spot.area};
    if (spot.leader && !placed.clamped) {
        drawLeader(*spot.leader, placed.pivot, clip, spot.opacity);
    }

    const Transform scaled{.scale = {spot.scale, spot.scale}};
    const bool reshaping = scaled.isReshaping();
    if (reshaping) {
        context.pushReshape(scaled, placed.pivot);
    }

    drawScreenGui(entry, Navigation::Look{.shown = true}, area, Transform{.opacity = spot.opacity}, clip, 0.0F, inert);
    if (reshaping) {
        context.popReshape();
    }

    if (placed.clamped && spot.arrow) {
        const math::Color accent = context.getColor(Theme::Color::Accent);
        DrawList& list = context.getFrameDrawList();
        Painter painter(list);
        painter.drawPolygon(placed.arrow, accent.withAlpha(accent.a * spot.opacity));
        context.play(list);
    }
}

// The leader runs under the GUI from its pivot to the point it names, which a dot marks, cut to the area of the viewer. Both draw as shapes, so their edges fade over one pixel at any angle.
void GuiHost::drawLeader(const GuiAnchor::Leader& leader, math::Vec2 pivot, const std::optional<math::Rect2D>& clip, float opacity) {
    const math::Color tone = leader.color.value_or(context.getColor(Theme::Color::Text));
    const math::Color color = tone.withAlpha(tone.a * opacity);
    const math::Vec2 span = leader.point - pivot;
    const float half = leader.width * 0.5F;
    const float dot = leader.width * kLeaderDotScale;
    const graphics2d::Shape2D line{
        .bounds = math::Rect2D::fromCenter((pivot + leader.point) * 0.5F, {span.getLength() + leader.width, leader.width}),
        .radii = {half, half, half, half},
        .rotation = span.getAngle(),
        .color = color,
    };

    DrawList& list = context.getFrameDrawList();
    Painter painter(list);
    if (clip) {
        painter.pushClip(*clip);
    }

    painter.drawShape(line);
    painter.drawShape({.kind = graphics2d::Shape2D::Kind::Ellipse, .bounds = math::Rect2D::fromCenter(leader.point, {dot * 2.0F, dot * 2.0F}), .color = color});
    if (clip) {
        painter.popClip();
    }

    context.play(list);
}

void GuiHost::drawPresented(const Mounted& entry, Presentation& presentation, const Navigation::Look& look, bool inert) {
    const PresentationStyle::Frame frame = presentationView.prepare(presentation, *entry.gui);
    const PresentationStyle::Layout layout = presentation.getLayout(frame);
    const Transform pose = presentationView.getPose(layout, look);
    const float lift = backend.getKeyboardOffset();
    Transform lifted = pose;
    lifted.offset -= math::Vec2{0.0F, lift};
    const bool detached = !presentation.isModal() && !inert;
    if (detached) {
        context.beginPane({.id = Panes::makeId("sheet", context.getId(&presentation)), .area = layout.surface.translated(lifted.offset)});
    }

    presentationView.drawChrome(presentation, layout, look, lifted, !inert);
    drawScreenGui(entry, look, layout.area, pose, frame.display, lift, inert);
    if (detached) {
        context.endPane();
    }
}

// A GUI that moves draws cut to its clip, its area for a screen of a stack and the display for a presentation, posed by the effect of its transition, and the keyboard lift moves what it draws and its clip up by `lift`, while its layout stays where its area places it. A GUI appears in the frame it first draws in, and a hidden GUI draws nothing, so it appears only once it shows.
void GuiHost::drawScreenGui(const Mounted& entry, const Navigation::Look& look, const math::Rect2D& area, const Transform& pose, const std::optional<math::Rect2D>& clip, float lift, bool inert) {
    if (entry.gui->isVisible() && entry.gui->getRoot().getDrawnFrame() == 0) {
        appeared = true;
    }

    const std::optional<math::Rect2D> liftedClip = clip ? std::optional(clip->translated({0.0F, -lift})) : std::nullopt;
    if (liftedClip) {
        backend.pushClip(*liftedClip);
    }

    const bool still = inert || look.inert;
    const bool suspended = focus.areTargetsSuspended();
    if (still) {
        focus.suspendTargets(true);
    }

    const std::uint64_t waitsBefore = images.getWaits();
    context.pushId(entry.gui.get());
    context.setKeyboardLift(lift);
    entry.gui->draw(context, area, pose);
    context.setKeyboardLift(0.0F);
    context.popId();
    if (images.keepsWaiting(*entry.gui, waitsBefore)) {
        waitingGuis.push_back(entry.gui.get());
    }

    if (still) {
        focus.suspendTargets(suspended);
    }

    if (liftedClip) {
        backend.popClip();
    }

    shownGuis.push_back(entry.gui.get());
    guiLayer.show(entry.gui, liftedClip, still);
}

bool GuiHost::isComplete(const Gui& gui) const {
    return gui.getRoot().getDrawnFrame() != 0 && std::ranges::find(waitingGuis, &gui) == waitingGuis.end();
}

// The GUIs of a leaving view take no input and no focus, and they draw into the image of their view right away.
void GuiHost::drawLeaving(core::Engine& engine, const core::SceneView& view) {
    context.beginPane({.id = kLeavingPane, .area = backend.getDisplayRect(), .input = false, .inert = true, .group = &kLeavingPane});
    focus.suspendTargets(true);
    collectGuis(engine, &view, false);
    followScenes(&view);
    drawGuis(0, drawnGuis.size(), false);
    followScenes(nullptr);
    drawnGuis.clear();
    focus.suspendTargets(false);
    context.endPane();
    backend.renderPanes(engine.getService<haylen::graphics2d::Renderer2D>(), &kLeavingPane);
}

void GuiHost::followScenes(const core::SceneView* view) {
    if (NativeViewCompositor* views = context.getNativeViews()) {
        views->follow(view);
    }
}

// The GUIs of the scenes that a loading view covers draw before it, in the pane of the GUIs that draw over it, so they keep their input and their focus while their scenes keep running.
void GuiHost::drawCovered(core::Engine& engine, const core::SceneView& view) {
    collectGuis(engine, &view, false);
    const std::size_t under = countUnderPresentation();
    if (under > 0) {
        drawUnder(engine, under);
    }

    context.beginPane({.id = kGuisPane, .area = backend.getDisplayRect()});
    drawGuis(under, drawnGuis.size(), false);
    drawnGuis.clear();
    context.endPane();
    backend.renderPanes(engine.getService<haylen::graphics2d::Renderer2D>(), nullptr);
}

// The GUIs of no scene take no input and no focus during an effect that shows both scenes. They draw first, so the GUIs of their regions lay out in the areas of this frame, but they reach the screen only once the effect drew.
void GuiHost::drawAbove(core::Engine& engine) {
    context.beginPane({.id = kAbovePane, .area = backend.getDisplayRect(), .input = false, .inert = true, .group = this});
    focus.suspendTargets(true);
    collectGuis(engine, nullptr, true);
    drawGuis(0, drawnGuis.size(), false);
    focus.suspendTargets(false);
    context.endPane();
}

// The GUIs of the debug tools draw over the GUIs of the app, the surfaces in a pane over the safe area that takes the pointer and the windows in panes of their own above them, which the debug layer draws over the layers of plugins, and the layer of the GUIs finds them on top of every GUI.
void GuiHost::drawDebugWindows() {
    if (!debugLayer.beginWindows()) {
        return;
    }

    const Context::UncountedScope uncounted(context);
    const math::Rect2D safe = backend.getSafeRect();
    if (!debugLayer.getSurfaces().empty()) {
        context.beginPane({.id = DebugLayer::kSurfacesPane, .area = safe, .group = static_cast<const Layer*>(&debugLayer)});
        drawDebugGuis(debugLayer.getSurfaces(), safe);
        context.endPane();
    }

    context.beginPane({.id = kDebugPane, .area = backend.getDisplayRect(), .input = false, .group = static_cast<const Layer*>(&debugLayer)});
    drawDebugGuis(debugLayer.getGuis(), safe);
    context.endPane();
    debugLayer.endWindows();
}

void GuiHost::drawDebugGuis(const std::vector<std::shared_ptr<Gui>>& tools, const math::Rect2D& safe) {
    for (const std::shared_ptr<Gui>& gui : tools) {
        gui->prepare(context);
        context.pushId(gui.get());
        gui->draw(context, safe);
        context.popId();
        guiLayer.show(gui, std::nullopt, false);
    }
}

// The messages keep inside the area of the app while its node draws and no modal presentation covers it, and lie in the safe area otherwise.
math::Rect2D GuiHost::getMessageArea() const {
    const math::Rect2D safe = backend.getLiftedSafeRect();
    const std::optional<Region>& area = navigation.getMessageArea();
    if (!area || navigation.getTopModal() != nullptr) {
        return safe;
    }

    const Component* node = area->gui->find(area->node);
    if (node == nullptr || node->getDrawnFrame() + 1 < context.getFrame() || node->getBounds().isEmpty()) {
        return safe;
    }

    return node->getBounds().intersection(safe);
}

// The GUIs under the topmost modal presentation draw in an inert pane, whose popups and windows never take the pointer either, and reach the screen before the presentation draws over them, without elements for screen readers. They shrink about the middle of the screen while a sheet near the top of a compact screen covers them.
void GuiHost::drawUnder(core::Engine& engine, std::size_t count) {
    context.beginPane({.id = kUnderPane, .area = backend.getDisplayRect(), .input = false, .inert = true, .group = &kUnderPane});
    const Presentation& top = *navigation.getTopModal();
    const float scale = presentationView.getBehindScale(top, navigation.getLook(*top.getScreen()));
    const Transform shrunk{.scale = {scale, scale}};
    const math::Vec2 middle = backend.getLiftedDisplayRect().getCenter();
    if (shrunk.isReshaping()) {
        context.pushReshape(shrunk, middle);
    }

    AccessibilityTree& tree = context.getAccessibility();
    tree.beginHidden();
    drawGuis(0, count, true);
    tree.endHidden();
    if (shrunk.isReshaping()) {
        context.popReshape();
    }

    context.endPane();
    backend.renderPanes(engine.getService<haylen::graphics2d::Renderer2D>(), &kUnderPane);
}

void GuiHost::drawCurrent(core::Engine& engine, const core::SceneView* view, bool safeAreaVisible) {
    const bool aboveTransition = view != nullptr && view->target.isValid() && engine.getService<core::SceneManager>().isShowingBothScenes();
    if (aboveTransition) {
        drawAbove(engine);
    }

    collectGuis(engine, view, !aboveTransition);
    followScenes(view);
    const std::size_t under = countUnderPresentation();
    if (under > 0) {
        drawUnder(engine, under);
    }

    context.beginPane({.id = kGuisPane, .area = backend.getDisplayRect()});
    drawGuis(under, drawnGuis.size(), false);
    followScenes(nullptr);
    drawnGuis.clear();
    textHandlesView.draw(backend.getLiftedSafeRect());
    textEditMenuView.draw(backend.getLiftedSafeRect());
    messageView.draw(navigation.getMessages(), getMessageArea());
    if (context.getAccessibility().isEnabled()) {
        layers.describeAccessibility(context.getAccessibility(), context);
        accessibilityProviders.describe(context.getAccessibility(), context, backend.getDisplayRect());
    }

    // The GUIs that no view shows, such as those of a covered scene, hear that they stopped drawing, while a surface draws its own GUIs.
    for (const std::shared_ptr<Mounted>& entry : guis) {
        if (entry->surface == nullptr && std::ranges::find(shownGuis, entry->gui.get()) == shownGuis.end()) {
            entry->gui->skip(context);
        }
    }

    context.endPane();
    drawDebugWindows();
    focus.endDraw();
    guiLayer.endShowing(context.getFrame());
    if (safeAreaVisible) {
        drawSafeArea();
    }

    // Every layer draws from the bottom, the layers of plugins under the GUIs first, the layer of the GUIs, the layers of plugins over them and the debug tools last.
    layers.removeEnded();
    layers.draw(context, engine.getService<haylen::graphics2d::Renderer2D>(), guiLayer);
}

// The bands outside the safe area and its outline draw over every GUI and every debug window, in a pane of the debug layer that takes no input.
void GuiHost::drawSafeArea() {
    const math::Rect2D display = backend.getDisplayRect();
    const math::Rect2D safe = backend.getSafeRect();
    const math::Color shade = context.getColor(Theme::Color::Danger).withAlpha(0.28F);
    const math::Color line = context.getColor(Theme::Color::Warning);
    context.beginPane({.id = kSafeAreaPane, .area = display, .input = false, .group = static_cast<const Layer*>(&debugLayer)});
    DrawList& list = context.getFrameDrawList();
    Painter painter(list);
    painter.drawShape({.bounds = math::Rect2D::fromMinMax(display.getMin(), {display.getRight(), safe.y}), .color = shade});
    painter.drawShape({.bounds = math::Rect2D::fromMinMax({display.x, safe.getBottom()}, display.getMax()), .color = shade});
    painter.drawShape({.bounds = math::Rect2D::fromMinMax({display.x, safe.y}, {safe.x, safe.getBottom()}), .color = shade});
    painter.drawShape({.bounds = math::Rect2D::fromMinMax({safe.getRight(), safe.y}, {display.getRight(), safe.getBottom()}), .color = shade});
    painter.drawOutline(safe, 0.0F, kSafeAreaLineWidth, line);
    drawSafeAreaLabel(painter, display, safe, line);
    context.play(list);
    context.endPane();
}

// The insets read in the widest band outside the safe area that holds them, on one line in the top or bottom band or a line per edge in a side band, so the label never covers the interface. Without such a band they read on a dark pill at the bottom of the screen.
void GuiHost::drawSafeAreaLabel(Painter& painter, const math::Rect2D& display, const math::Rect2D& safe, math::Color color) {
    const float top = safe.y - display.y;
    const float right = display.getRight() - safe.getRight();
    const float bottom = display.getBottom() - safe.getBottom();
    const float left = safe.x - display.x;
    const float padding = kSafeAreaLabelSize * 0.5F;
    text::Style style = Typography::getStyle(context, Theme::Font::Caption);
    style.size = kSafeAreaLabelSize;
    style.color = color;

    const LayoutContext layout(context);
    const std::string line = std::format("Safe area: top {:.0f}, right {:.0f}, bottom {:.0f}, left {:.0f}", top, right, bottom, left);
    const math::Vec2 lineSize = Typography::layout(context, Theme::Font::Caption, line, style)->size;
    if (std::max(top, bottom) >= lineSize.y + padding) {
        const float y = bottom >= lineSize.y + padding ? safe.getBottom() + (bottom - lineSize.y) * 0.5F : display.y + (top - lineSize.y) * 0.5F;
        Typography::drawLayout(painter, context, Theme::Font::Caption, line, style, {layout.floorX(display.getCenter().x - lineSize.x * 0.5F), layout.roundY(y)});
        return;
    }

    const std::string lines = std::format("Safe area\ntop {:.0f}\nright {:.0f}\nbottom {:.0f}\nleft {:.0f}", top, right, bottom, left);
    const math::Vec2 linesSize = Typography::layout(context, Theme::Font::Caption, lines, style)->size;
    if (std::max(left, right) >= linesSize.x + padding * 2.0F) {
        const float x = left >= linesSize.x + padding * 2.0F ? display.x + (left - linesSize.x) * 0.5F : safe.getRight() + (right - linesSize.x) * 0.5F;
        Typography::drawLayout(painter, context, Theme::Font::Caption, lines, style, {layout.floorX(x), layout.roundY(safe.getCenter().y - linesSize.y * 0.5F)});
        return;
    }

    const math::Vec2 corner{layout.floorX(display.getCenter().x - lineSize.x * 0.5F), layout.roundY(display.getBottom() - lineSize.y - padding * 3.0F)};
    const math::Rect2D pill = math::Rect2D::fromMinMax({corner.x - padding, corner.y - padding * 0.5F}, {corner.x + lineSize.x + padding, corner.y + lineSize.y + padding * 0.5F});
    const float radius = pill.height * 0.5F;
    painter.drawShape({.bounds = pill, .radii = {radius, radius, radius, radius}, .color = math::Color::black().withAlpha(0.78F)});
    Typography::drawLayout(painter, context, Theme::Font::Caption, line, style, corner);
}

const GuiHost::Mounted& GuiHost::findRegionHost(const Region& region) const {
    const auto found = std::ranges::find_if(guis, [&](const std::shared_ptr<Mounted>& entry) { return entry->gui == region.gui; });
    if (!region.gui || found == guis.end()) {
        throw std::invalid_argument("The GUI of a region must be mounted.");
    }
    if (region.gui->find(region.node) == nullptr) {
        throw std::invalid_argument(std::format("The GUI of the region has no node with the id \"{}\".", region.node));
    }
    return **found;
}

const Gui* GuiHost::findFrame(const Gui& gui) const {
    const Gui* frame = &gui;
    while (true) {
        const auto found = std::ranges::find(guis, frame, [](const std::shared_ptr<Mounted>& entry) { return entry->gui.get(); });
        const std::shared_ptr<Gui> outer = found != guis.end() ? (*found)->host.lock() : nullptr;
        if (!outer) {
            return frame;
        }

        frame = outer.get();
    }
}

bool GuiHost::isMounted(const Gui& gui) const {
    return std::ranges::any_of(guis, [&](const std::shared_ptr<Mounted>& entry) { return entry->gui.get() == &gui; });
}

bool GuiHost::hasGuis(const Surface& surface) const {
    return std::ranges::any_of(guis, [&surface](const std::shared_ptr<Mounted>& entry) { return entry->surface == &surface; });
}

const Surface* GuiHost::findSurface(const Gui& gui) const {
    const auto found = std::ranges::find(guis, &gui, [](const std::shared_ptr<Mounted>& entry) { return entry->gui.get(); });
    return found != guis.end() ? (*found)->surface : nullptr;
}

std::shared_ptr<Gui> GuiHost::findMounted(const Gui* gui) const {
    const auto found = std::ranges::find_if(guis, [&](const std::shared_ptr<Mounted>& entry) { return entry->gui.get() == gui; });
    return found != guis.end() ? (*found)->gui : nullptr;
}

} // namespace haylen::ui
