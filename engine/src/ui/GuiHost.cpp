#include "ui/GuiHost.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <format>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>

#include <imgui_internal.h>

#include "haylen/2d/graphics/Camera.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/graphics/Shape.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/SceneView.hpp"
#include "haylen/ui/AnchoredLayout.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/ImGuiConverter.hpp"
#include "haylen/ui/ImageLibrary.hpp"
#include "haylen/ui/Presentation.hpp"
#include "haylen/ui/Screen.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/Transform.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/layers/GuiLayer.hpp"
#include "haylen/ui/layers/LayerStack.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/MessageView.hpp"
#include "ui/PresentationView.hpp"
#include "ui/editing/TextEditMenuView.hpp"
#include "ui/editing/TextHandlesView.hpp"
#include "ui/layers/DebugLayer.hpp"

namespace haylen::ui {

GuiHost::GuiHost(const Parts& parts) : context(parts.context), backend(parts.backend), focus(parts.focus), navigation(parts.navigation), images(parts.images), presentationView(parts.presentationView), textHandlesView(parts.textHandlesView), textEditMenuView(parts.textEditMenuView), messageView(parts.messageView), layers(parts.layers), guiLayer(parts.guiLayer), debugLayer(parts.debugLayer) {}

void GuiHost::add(Mounted entry) {
    entry.order = nextOrder++;
    if (entry.hostNode.empty()) {
        entry.drawOrder = entry.order;
        entry.drawLayer = entry.screen != nullptr ? kPresentationLayer : entry.layer;
    }

    guis.push_back(std::move(entry));
}

std::shared_ptr<Gui> GuiHost::remove(const Gui& gui) {
    const auto found = std::ranges::find_if(guis, [&](const Mounted& entry) { return entry.gui.get() == &gui; });
    if (found == guis.end()) {
        return nullptr;
    }

    gui.checkNotPreparing();
    std::shared_ptr<Gui> removed = found->gui;
    guis.erase(found);
    return removed;
}

void GuiHost::moveScreen(const Gui& gui, const Region& region) {
    const Mounted host = findRegionHost(region);
    const auto found = std::ranges::find_if(guis, [&](const Mounted& entry) { return entry.gui.get() == &gui; });
    if (found == guis.end()) {
        return;
    }

    found->scene = host.scene;
    found->scened = host.scened;
    found->host = region.gui;
    found->hostNode = region.node;
    found->drawLayer = host.drawLayer;
    found->drawOrder = host.drawOrder;
}

void GuiHost::beginDraw() {
    shownGuis.clear();
    guiLayer.beginShowing();
    waitingGuis.clear();
    prepareGuis();
    focus.beginDraw();
}

// Collects the GUIs a view draws in layer order, into storage every frame reuses: those of its scenes, those of no scene, or both. A scene in the current view and in a leaving view, such as one under a transparent scene pushed through an effect that shows both, keeps its GUIs in the current view. A GUI of a region draws right after the GUI of its region, which lays out the area first. The anchored GUIs of a layer learn where their anchors put them and draw under the other GUIs of the layer, the farthest first, so a nearer label covers a farther one and takes the pointer over it.
void GuiHost::collectGuis(core::Engine& engine, const core::SceneView& view, bool sceneGuis, bool freeGuis) {
    const std::vector<core::SceneView>& views = engine.getService<core::SceneManager>().getViews();
    const auto current = std::ranges::find_if(views, &core::SceneView::current);
    // clang-format off
    const auto shows = [](const core::SceneView& candidate, const core::Scene* scene) {
        return std::ranges::any_of(candidate.scenes, [scene](const std::shared_ptr<core::Scene>& shown) { return shown.get() == scene; });
    };
    // clang-format on

    drawnGuis.clear();
    for (const Mounted& entry : guis) {
        if (!entry.scened) {
            if (freeGuis) {
                drawnGuis.push_back(&entry);
            }

            continue;
        }

        const std::shared_ptr<const core::Scene> scene = entry.scene.lock();
        if (sceneGuis && scene && shows(view, scene.get()) && (view.current || current == views.end() || !shows(*current, scene.get()))) {
            drawnGuis.push_back(&entry);
        }
    }

    const GuiAnchor::Frame frame{.display = backend.getDisplayRect(), .safe = backend.getSafeRect(), .number = context.getFrame(), .seconds = context.getDeltaSeconds()};
    for (const Mounted* entry : drawnGuis) {
        if (entry->gui->getAnchor()) {
            entry->gui->locate(frame);
        }
    }

    // clang-format off
    std::ranges::sort(drawnGuis, [](const Mounted* lhs, const Mounted* rhs) {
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
std::optional<math::Rect> GuiHost::findArea(const Mounted& entry) const {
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

// Collections bind their cells and run their binders before anything draws, where Lua may run. A binder may unmount other GUIs, so the pass walks a copy and skips GUIs that are gone.
void GuiHost::prepareGuis() {
    preparing.clear();
    for (const Mounted& entry : guis) {
        preparing.push_back(entry.gui);
    }

    for (const std::shared_ptr<Gui>& gui : preparing) {
        if (gui->isVisible() && isMounted(*gui)) {
            gui->prepare(context);
        }
    }

    preparing.clear();
}

void GuiHost::beginWindow(const char* name, ImGuiWindowFlags flags, const std::optional<math::Rect>& area) {
    const math::Rect covered = area.value_or(backend.getDisplayRect());
    ImGui::SetNextWindowPos(ImGuiConverter::toImVec2(covered.getMin()));
    ImGui::SetNextWindowSize(ImGuiConverter::toImVec2(covered.getSize()));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0F, 0.0F});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0F);
    // The UI places the windows of the GUIs, so a press on them never moves one, which would also focus it and close the popups above it.
    const ImGuiWindowFlags common = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoScrollWithMouse;
    ImGui::Begin(name, nullptr, common | flags);
    ImGui::PopStyleVar(2);
    backend.noteGuiWindow(ImGui::GetCurrentWindow()->ID);
}

// Every GUI moves up together while the on-screen keyboard would cover the focused text field.
void GuiHost::drawGuis(std::size_t first, std::size_t last, bool inert) {
    for (std::size_t index = first; index < last; ++index) {
        const Mounted& entry = *drawnGuis[index];
        drawGui(entry, inert);
    }
}

// The GUIs that collect before the GUI of the topmost presentation lie under it, or none while no presentation shows.
std::size_t GuiHost::countUnderPresentation() const {
    const Presentation* top = navigation.getTopModal();
    if (top == nullptr) {
        return 0;
    }

    const auto found = std::ranges::find(drawnGuis, top->getScreen()->getGui().get(), [](const Mounted* entry) { return entry->gui.get(); });
    return static_cast<std::size_t>(std::distance(drawnGuis.begin(), found));
}

// The GUI of a screen draws where the look of its screen places it, cut to its area while it moves, and without input while its transition plays. The GUI of a presentation draws over its backdrop and surface, and a sheet that is not modal draws in a window of its own above the GUIs of the app, so it takes the pointer over its surface while they keep theirs.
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

    const std::optional<math::Rect> area = findArea(entry);
    if (!area) {
        return;
    }

    const math::Rect display = backend.getDisplayRect();
    const math::Vec2 offset = getLookOffset(look, *area, display.getBottom() - area->y);
    drawScreenGui(entry, look, *area, offset, offset != math::Vec2{} ? std::optional(*area) : std::nullopt, backend.getKeyboardOffset(), inert, getLookOpacity(look));
}

// An anchored GUI draws at the size it measures where its anchor put it in this frame, scaled around its pivot, faded by its spot and cut to the area of its viewer, with the arrow toward its point while it slides along the edge of the safe area, and nothing while its anchor hides it.
void GuiHost::drawAnchored(const Mounted& entry, bool inert) {
    const GuiAnchor::Spot& spot = entry.gui->getSpot();
    if (spot.moving) {
        context.requestFrame();
    }

    if (!spot.visible || spot.opacity <= 0.0F || spot.scale <= 0.0F) {
        return;
    }

    const math::Vec2 size = entry.gui->measure(context, backend.getDisplayRect().width);
    const AnchoredLayout::Result placed = AnchoredLayout::place(spot, size, backend.getSafeRect());
    const math::Rect area{placed.pivot.x - spot.pivot.x * size.x, placed.pivot.y - spot.pivot.y * size.y, size.x, size.y};
    // The leader draws before the scale of the GUI, which shrinks the GUI around its pivot and would pull the end of the leader off the point it names.
    const std::optional<math::Rect> clip = spot.area.isEmpty() ? std::nullopt : std::optional<math::Rect>{spot.area};
    if (spot.leader && !placed.clamped) {
        drawLeader(*spot.leader, placed.pivot, clip, spot.opacity);
    }

    const Transform scaled{.scale = {spot.scale, spot.scale}};
    const bool reshaping = scaled.isReshaping();
    if (reshaping) {
        context.pushReshape(scaled, placed.pivot);
    }

    drawScreenGui(entry, Navigation::Look{.shown = true}, area, {}, clip, 0.0F, inert, spot.opacity);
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
void GuiHost::drawLeader(const GuiAnchor::Leader& leader, math::Vec2 pivot, const std::optional<math::Rect>& clip, float opacity) {
    const math::Color tone = leader.color.value_or(context.getColor(Theme::Color::Text));
    const math::Color color = tone.withAlpha(tone.a * opacity);
    const math::Vec2 span = leader.point - pivot;
    const float half = leader.width * 0.5F;
    const float dot = leader.width * kLeaderDotScale;
    const graphics2d::Shape line{
        .bounds = math::Rect::fromCenter((pivot + leader.point) * 0.5F, {span.getLength() + leader.width, leader.width}),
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
    painter.drawShape({.kind = graphics2d::Shape::Kind::Ellipse, .bounds = math::Rect::fromCenter(leader.point, {dot * 2.0F, dot * 2.0F}), .color = color});
    if (clip) {
        painter.popClip();
    }

    context.play(list);
}

// A screen that fades in or out draws at the share of the way it came.
float GuiHost::getLookOpacity(const Navigation::Look& look) noexcept {
    return look.effect == NavigationTransition::Effect::Fade ? 1.0F - look.distance : 1.0F;
}

void GuiHost::drawPresented(const Mounted& entry, Presentation& presentation, const Navigation::Look& look, bool inert) {
    const Presentation::Frame frame = presentationView.prepare(presentation, *entry.gui);
    const Presentation::Layout layout = presentation.getLayout(frame);
    const math::Vec2 offset = presentationView.getOffset(layout, look);
    const float lift = backend.getKeyboardOffset();
    const math::Vec2 lifted = offset - math::Vec2{0.0F, lift};
    const bool detached = !presentation.isModal() && !inert;
    if (detached) {
        const math::Rect surface = layout.surface.translated(lifted);
        std::array<char, 40> name{};
        std::snprintf(name.data(), name.size(), "##haylen-sheet%p", static_cast<const void*>(&presentation));
        ImGui::SetNextWindowPos(ImGuiConverter::toImVec2(surface.getMin()));
        ImGui::SetNextWindowSize(ImGuiConverter::toImVec2(surface.getSize()));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0F, 0.0F});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0F);
        ImGui::Begin(name.data(), nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoNavInputs);
        ImGui::PopStyleVar(2);
        backend.noteGuiWindow(ImGui::GetCurrentWindow()->ID);
    }

    presentationView.drawChrome(presentation, layout, look, lifted, !inert);
    drawScreenGui(entry, look, layout.area, offset, frame.display, lift, inert, getLookOpacity(look));
    if (detached) {
        ImGui::End();
    }
}

// A GUI that moves draws cut to its clip, its area for a screen of a stack and the display for a presentation, and the keyboard lift moves what it draws and its clip up by `lift`, while its layout stays where its area places it. A GUI appears in the frame it first draws in, and a hidden GUI draws nothing, so it appears only once it shows.
void GuiHost::drawScreenGui(const Mounted& entry, const Navigation::Look& look, const math::Rect& area, math::Vec2 offset, const std::optional<math::Rect>& clip, float lift, bool inert, float opacity) {
    if (entry.gui->isVisible() && entry.gui->getRoot().getDrawnFrame() == 0) {
        appeared = true;
    }

    const std::optional<math::Rect> liftedClip = clip ? std::optional(clip->translated({0.0F, -lift})) : std::nullopt;
    if (liftedClip) {
        ImGui::PushClipRect(ImGuiConverter::toImVec2(liftedClip->getMin()), ImGuiConverter::toImVec2(liftedClip->getMax()), true);
    }

    const bool still = inert || look.inert;
    const bool suspended = focus.areTargetsSuspended();
    if (still) {
        backend.beginInert();
        focus.suspendTargets(true);
    }

    const std::uint64_t waitsBefore = images.getWaits();
    ImGui::PushID(entry.gui.get());
    context.setKeyboardLift(lift);
    entry.gui->draw(context, area.translated(offset), opacity);
    context.setKeyboardLift(0.0F);
    ImGui::PopID();
    if (images.getWaits() != waitsBefore) {
        waitingGuis.push_back(entry.gui.get());
    }

    if (still) {
        focus.suspendTargets(suspended);
        backend.endInert();
    }
    if (liftedClip) {
        ImGui::PopClipRect();
    }

    shownGuis.push_back(entry.gui.get());
    guiLayer.show(entry.gui, liftedClip, still);
}

bool GuiHost::isComplete(const Gui& gui) const {
    return gui.getRoot().getDrawnFrame() != 0 && std::ranges::find(waitingGuis, &gui) == waitingGuis.end();
}

// A slide moves the screen across the width of its area, mirrored in a right to left interface, and a rise moves it down by the room under the top of what rises.
math::Vec2 GuiHost::getLookOffset(const Navigation::Look& look, const math::Rect& area, float riseRoom) const {
    switch (look.effect) {
    case NavigationTransition::Effect::Slide: {
        const float mirror = context.isRightToLeft() ? -1.0F : 1.0F;
        return {look.distance * look.side * mirror * area.width, 0.0F};
    }
    case NavigationTransition::Effect::Rise:
        return {0.0F, look.distance * riseRoom};
    case NavigationTransition::Effect::None:
    case NavigationTransition::Effect::Fade:
        break;
    }

    return {};
}

// The GUIs of a leaving view take no input and no focus, and they draw into the image of their view right away.
void GuiHost::drawLeaving(core::Engine& engine, const core::SceneView& view) {
    beginWindow("##haylen-leaving", ImGuiWindowFlags_NoInputs);
    focus.suspendTargets(true);
    collectGuis(engine, view, true, false);
    drawGuis(0, drawnGuis.size(), false);
    focus.suspendTargets(false);
    const ImGuiWindow& window = *ImGui::GetCurrentWindow();
    ImGui::End();
    backend.renderWindow(engine.getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer(), window);
}

// The GUIs of no scene take no input and no focus during an effect that shows both scenes. They draw first, so the GUIs of their regions lay out in the areas of this frame, but they reach the screen only once the effect drew.
void GuiHost::drawAbove(core::Engine& engine, const core::SceneView& view) {
    backend.beginDeferring(this);
    beginWindow("##haylen-above", ImGuiWindowFlags_NoInputs);
    focus.suspendTargets(true);
    collectGuis(engine, view, false, true);
    drawGuis(0, drawnGuis.size(), false);
    focus.suspendTargets(false);
    ImGui::End();
    backend.endDeferring();
}

// The GUIs of the debug tools draw over the GUIs of the app, the surfaces in a window over the safe area that takes the pointer and the windows in a window of their own above them, whose lists the debug layer draws over the layers of plugins, and the layer of the GUIs finds them on top of every GUI.
void GuiHost::drawDebugWindows() {
    if (!debugLayer.beginWindows()) {
        return;
    }

    const math::Rect safe = backend.getSafeRect();
    if (!debugLayer.getSurfaces().empty()) {
        beginWindow(DebugLayer::kSurfacesWindow.data(), ImGuiWindowFlags_None, safe);
        drawDebugGuis(debugLayer.getSurfaces(), safe);
        ImGui::End();
    }

    beginWindow("##haylen-debug", ImGuiWindowFlags_NoInputs);
    drawDebugGuis(debugLayer.getGuis(), safe);
    ImGui::End();
    debugLayer.endWindows();
}

void GuiHost::drawDebugGuis(const std::vector<std::shared_ptr<Gui>>& tools, const math::Rect& safe) {
    for (const std::shared_ptr<Gui>& gui : tools) {
        gui->prepare(context);
        ImGui::PushID(gui.get());
        gui->draw(context, safe);
        ImGui::PopID();
        guiLayer.show(gui, std::nullopt, false);
    }
}

// The messages keep inside the area of the app while its node draws and no modal presentation covers it, and lie in the safe area otherwise.
math::Rect GuiHost::getMessageArea() const {
    const math::Rect safe = backend.getLiftedSafeRect();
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

// The GUIs under the topmost modal presentation draw in a window of their own that takes no input, with child windows that never take the pointer, and reach the screen before the presentation draws over them, without elements for screen readers. They shrink about the middle of the screen while a sheet near the top of a compact screen covers them.
void GuiHost::drawUnder(core::Engine& engine, std::size_t count) {
    beginWindow("##haylen-under", ImGuiWindowFlags_NoInputs);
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

    const ImGuiWindow& window = *ImGui::GetCurrentWindow();
    ImGui::End();
    backend.renderWindow(engine.getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer(), window);
}

void GuiHost::drawCurrent(core::Engine& engine, const core::SceneView& view, bool safeAreaVisible) {
    const bool aboveTransition = view.target.isValid() && engine.getService<core::SceneManager>().isShowingBothScenes();
    if (aboveTransition) {
        drawAbove(engine, view);
    }

    collectGuis(engine, view, true, !aboveTransition);
    const std::size_t under = countUnderPresentation();
    if (under > 0) {
        drawUnder(engine, under);
    }

    beginWindow("##haylen-guis", ImGuiWindowFlags_NoNavInputs);
    drawGuis(under, drawnGuis.size(), false);
    textHandlesView.draw(backend.getLiftedSafeRect());
    textEditMenuView.draw(backend.getLiftedSafeRect());
    messageView.draw(navigation.getMessages(), getMessageArea());
    if (context.getAccessibility().isEnabled()) {
        layers.describeAccessibility(context.getAccessibility(), context);
    }

    // The GUIs that no view shows, such as those of a covered scene, hear that they stopped backend.
    for (const Mounted& entry : guis) {
        if (std::ranges::find(shownGuis, entry.gui.get()) == shownGuis.end()) {
            entry.gui->skip(context);
        }
    }

    ImGui::End();
    drawDebugWindows();
    focus.endDraw();
    guiLayer.endShowing(context.getFrame());
    if (safeAreaVisible) {
        drawSafeArea();
    }

    // Every layer draws from the bottom, the layers of plugins under the GUIs first, the ImGui layer with the GUIs, the layers of plugins over them and the debug tools last.
    graphics2d::Camera camera;
    camera.anchor = graphics2d::Camera::Anchor::TopLeft;
    camera.setZoom({backend.getScale(), backend.getScale()});
    layers.removeEnded();
    layers.draw({.renderer = engine.getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer(), .camera = camera});
}

void GuiHost::drawSafeArea() {
    const math::Rect display = backend.getDisplayRect();
    const math::Rect safe = backend.getSafeRect();
    const ImU32 shade = ImGuiConverter::toImU32(context.getColor(Theme::Color::Danger).withAlpha(0.28F));
    const ImU32 line = ImGuiConverter::toImU32(context.getColor(Theme::Color::Warning));
    ImDrawList& list = *ImGui::GetForegroundDrawList();
    list.AddRectFilled({display.x, display.y}, {display.getRight(), safe.y}, shade);
    list.AddRectFilled({display.x, safe.getBottom()}, {display.getRight(), display.getBottom()}, shade);
    list.AddRectFilled({display.x, safe.y}, {safe.x, safe.getBottom()}, shade);
    list.AddRectFilled({safe.getRight(), safe.y}, {display.getRight(), safe.getBottom()}, shade);
    list.AddRect({safe.x, safe.y}, {safe.getRight(), safe.getBottom()}, line, 0.0F, 3.0F);
    drawSafeAreaLabel(list, display, safe, line);
}

// The insets read in the widest band outside the safe area that holds them, on one line in the top or bottom band or a line per edge in a side band, so the label never covers the interface. Without such a band they read on a dark pill at the bottom of the screen.
void GuiHost::drawSafeAreaLabel(ImDrawList& list, const math::Rect& display, const math::Rect& safe, ImU32 color) {
    const float top = safe.y - display.y;
    const float right = display.getRight() - safe.getRight();
    const float bottom = display.getBottom() - safe.getBottom();
    const float left = safe.x - display.x;
    ImFont* font = ImGui::GetFont();
    const float size = kSafeAreaLabelSize;
    const float padding = size * 0.5F;
    const std::string line = std::format("Safe area: top {:.0f}, right {:.0f}, bottom {:.0f}, left {:.0f}", top, right, bottom, left);
    const ImVec2 lineSize = font->CalcTextSizeA(size, std::numeric_limits<float>::max(), 0.0F, line.c_str());
    if (std::max(top, bottom) >= lineSize.y + padding) {
        const float y = bottom >= lineSize.y + padding ? safe.getBottom() + (bottom - lineSize.y) * 0.5F : display.y + (top - lineSize.y) * 0.5F;
        list.AddText(font, size, {std::floor(display.getCenter().x - lineSize.x * 0.5F), std::floor(y)}, color, line.c_str());
        return;
    }

    const std::string lines = std::format("Safe area\ntop {:.0f}\nright {:.0f}\nbottom {:.0f}\nleft {:.0f}", top, right, bottom, left);
    const ImVec2 linesSize = font->CalcTextSizeA(size, std::numeric_limits<float>::max(), 0.0F, lines.c_str());
    if (std::max(left, right) >= linesSize.x + padding * 2.0F) {
        const float x = left >= linesSize.x + padding * 2.0F ? display.x + (left - linesSize.x) * 0.5F : safe.getRight() + (right - linesSize.x) * 0.5F;
        list.AddText(font, size, {std::floor(x), std::floor(safe.getCenter().y - linesSize.y * 0.5F)}, color, lines.c_str());
        return;
    }

    const ImVec2 corner{std::floor(display.getCenter().x - lineSize.x * 0.5F), std::floor(display.getBottom() - lineSize.y - padding * 3.0F)};
    list.AddRectFilled({corner.x - padding, corner.y - padding * 0.5F}, {corner.x + lineSize.x + padding, corner.y + lineSize.y + padding * 0.5F}, IM_COL32(0, 0, 0, 200), lineSize.y);
    list.AddText(font, size, corner, color, line.c_str());
}

const GuiHost::Mounted& GuiHost::findRegionHost(const Region& region) const {
    const auto found = std::ranges::find_if(guis, [&](const Mounted& entry) { return entry.gui == region.gui; });
    if (!region.gui || found == guis.end()) {
        throw std::invalid_argument("The GUI of a region must be mounted.");
    }
    if (region.gui->find(region.node) == nullptr) {
        throw std::invalid_argument(std::format("The GUI of the region has no node with the id \"{}\".", region.node));
    }
    return *found;
}

bool GuiHost::isMounted(const Gui& gui) const {
    return std::ranges::any_of(guis, [&](const Mounted& entry) { return entry.gui.get() == &gui; });
}

std::shared_ptr<Gui> GuiHost::findMounted(const Gui* gui) const {
    const auto found = std::ranges::find_if(guis, [&](const Mounted& entry) { return entry.gui.get() == gui; });
    return found != guis.end() ? found->gui : nullptr;
}

} // namespace haylen::ui
