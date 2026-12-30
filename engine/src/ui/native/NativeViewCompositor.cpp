#include "ui/native/NativeViewCompositor.hpp"

#include <algorithm>
#include <cmath>
#include <span>
#include <string>
#include <utility>

#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/SceneView.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/ExternalTexture.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/platform/PlatformPlugin.hpp"
#include "haylen/platform/PluginStreams.hpp"
#include "haylen/platform/VideoStream.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/DisplayList.hpp"
#include "haylen/ui/NodeTable.hpp"
#include "platform/ContractOutputs.hpp"

namespace haylen::ui {

NativeViewCompositor::NativeViewCompositor(core::Engine& owner, platform::NativeViewsClient service, Destination shown, std::uint64_t& numbers) : engine(owner), views(service), destination(shown), nextId(numbers), logsCovers(owner.getDevelopmentSession() != nullptr) {
    if (views.isPresent()) {
        stacking = views.getStacking();
    }

    engine.getGraphics().follow({.released = [this](gpu::Device&) { releaseSurfaces(); }}, lifetime.getLifetime());
}

// The GPU device lets go of the surface of an overlay before the platform removes the overlay.
NativeViewCompositor::~NativeViewCompositor() {
    releaseSurfaces();
    for (Overlay& overlay : overlays) {
        overlay.client.release();
    }
}

void NativeViewCompositor::releaseSurfaces() {
    gpu::Device& gpu = engine.getGraphics().getGpu();
    for (Overlay& overlay : overlays) {
        if (overlay.surface != 0) {
            gpu.removeSurface(overlay.surface);
            overlay.surface = 0;
        }
    }
}

// A render target holds no window that a view could lie in, and the engine erases nothing from the canvas of an output, which the views of the `cutouts` stacking need.
std::shared_ptr<PlatformView> NativeViewCompositor::create(PlatformView::Request request, std::string_view params) {
    if (request.mode == platform::NativeViewsClient::Mode::Layered && destination.kind == Destination::Kind::Target) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "A GUI in a render target shows a native view only as a picture. Set the \"mode\" of the node to \"texture\" or \"stream\".");
    }

    if (request.mode == platform::NativeViewsClient::Mode::Layered && destination.kind == Destination::Kind::Output && stacking == platform::NativeViewsClient::Stacking::Cutouts) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "This platform shows native views under the canvas of the window of the app alone, so a GUI on an output shows a native view only as a picture. Set the \"mode\" of the node to \"texture\" or \"stream\".");
    }

    const std::uint64_t id = nextId++;
    return PlatformView::create(views, id, std::move(request), params, destination.output);
}

std::optional<graphics::Texture> NativeViewCompositor::findPicture(std::string_view plugin, std::string_view stream) {
    if (stream.empty()) {
        return std::nullopt;
    }

    platform::PlatformPlugin* platform = engine.findService<platform::PlatformPlugin>();
    const std::shared_ptr<platform::VideoStream> found = platform != nullptr ? platform->getStreams().findVideo(plugin, stream) : nullptr;
    if (found == nullptr) {
        return std::nullopt;
    }

    platform->watch(engine, found);
    return found->getExternalTexture()->getTexture(engine.getGraphics());
}

void NativeViewCompositor::beginFrame() noexcept {
    lists.clear();
    placed.clear();
    layerCovers.clear();
}

void NativeViewCompositor::follow(const core::SceneView* view) noexcept {
    sceneView = view;
    scenePlacement.reset();
}

void NativeViewCompositor::noteLayer(const math::Rect2D& painted) {
    if (!painted.isEmpty()) {
        layerCovers.push_back(painted);
    }
}

void NativeViewCompositor::noteList(const DisplayList& list, const NodeTable* table) {
    lists.push_back({.list = &list, .table = table});
}

// A GUI draws into its own list, which it noted as it began, so the view lies among the nodes of that list and under the lists noted after it.
void NativeViewCompositor::place(const std::shared_ptr<PlatformView>& view, const Component& node, const DisplayList& list, const Placement& placement) {
    const auto noted = std::ranges::find(lists, &list, &Noted::list);
    if (noted == lists.end()) {
        return;
    }

    // A picture draws into the image of its scene, so it already shows as the image does.
    std::optional<core::TransitionEffect::Placement> scene = core::TransitionEffect::Placement{};
    if (sceneView != nullptr && !placement.picture) {
        if (!scenePlacement) {
            scenePlacement = engine.getService<core::SceneManager>().getPlacement(*sceneView);
        }

        scene = *scenePlacement;
    }

    placed.push_back({.view = view, .node = &node, .placement = placement, .list = static_cast<std::size_t>(noted - lists.begin()), .scene = scene});
}

// The lists belong to the GUIs that drew this frame, so the views read them before any GUI changes again. Each view takes the layer of its place among the views in the order they drew, and a view that content of the GUIs draws over gets the overlay of its layer.
void NativeViewCompositor::publish(const Mapping& value, graphics2d::Renderer2D& renderer, Backend& backend) {
    mapping = value;
    std::size_t used = 0;
    bool moved = false;
    for (std::size_t layer = 0; layer < placed.size(); ++layer) {
        const Placed& entry = placed[layer];
        const std::shared_ptr<PlatformView> view = entry.view.lock();
        if (view == nullptr || view->hasFailed()) {
            continue;
        }

        platform::NativeViewClient::Frame frame = makeFrame(entry.placement);
        followScene(frame, entry.scene);
        frame.layer = static_cast<std::uint32_t>(layer);
        touchRegions.clear();
        const bool covered = frame.visible && !entry.placement.picture && collectCovers(entry, backend);
        frame.touchRegions = touchRegions;
        moved = moved || (!entry.placement.picture && view->moves(frame));
        view->update(frame);
        if (frame.visible && !entry.placement.picture && stacking == platform::NativeViewsClient::Stacking::Cutouts && destination.kind == Destination::Kind::Window) {
            engine.getFrameComposer().cutWindow();
        }

        // The content over a view of a scene that moves moves with it, so it draws where the image of the scene shows it.
        const bool overlaid = covered && stacking == platform::NativeViewsClient::Stacking::Overlays && !overlaysFailed;
        view->setOverlayBand(overlaid ? moveWithScene(frame.rect, *entry.scene).intersection(frame.clip) : math::Rect2D());
        if (overlaid) {
            drawOverlay(used, frame.layer, view->getOverlayBand(), entry.placement.cut, *entry.scene, renderer, backend);
            ++used;
        }
    }

    hideOverlays(used);
    lists.clear();
    placed.clear();
    layerCovers.clear();

    // The views move in the window while the GPU draws what lies around them, so the frame that moves one presents with the window, where the platform has such a present, and the view never lags behind its node.
    if (moved) {
        engine.getGraphics().getGpu().presentWithWindow();
    }
}

void NativeViewCompositor::noteHidden() {
    engine.getGraphics().getGpu().presentWithWindow();
}

math::Vec2 NativeViewCompositor::toUnits(math::Vec2 pixels) const noexcept {
    return {pixels.x / mapping.scale.x, pixels.y / mapping.scale.y};
}

math::Rect2D NativeViewCompositor::toPixels(const math::Rect2D& rect) const noexcept {
    const math::Vec2 first = mapping.origin + math::Vec2{rect.getMin().x * mapping.scale.x, rect.getMin().y * mapping.scale.y};
    const math::Vec2 second = mapping.origin + math::Vec2{rect.getMax().x * mapping.scale.x, rect.getMax().y * mapping.scale.y};
    return math::Rect2D::fromMinMax(math::Vec2::min(first, second), math::Vec2::max(first, second));
}

// The transforms of the nodes scale and move the node about the point zero of the UI, which the frame turns into a transform about the origin of the window: a point of the rectangle lands at its scale plus the translation.
platform::NativeViewClient::Frame NativeViewCompositor::makeFrame(const Placement& placement) const {
    const math::Vec2 scale = placement.reshape.scale;
    const math::Vec2 offset = placement.reshape.offset;
    platform::NativeViewClient::Frame frame;
    frame.rect = toPixels(placement.bounds);
    frame.linear = {scale.x, 0.0F, 0.0F, scale.y};
    frame.translation = {mapping.origin.x * (1.0F - scale.x) + mapping.scale.x * offset.x, mapping.origin.y * (1.0F - scale.y) + mapping.scale.y * offset.y};
    frame.opacity = placement.reshape.color.a;
    frame.dragsHorizontally = placement.dragsHorizontally;
    frame.dragsVertically = placement.dragsVertically;
    const float pixels = std::min(mapping.scale.x, mapping.scale.y);
    frame.radii = {placement.radii[0] * pixels, placement.radii[1] * pixels, placement.radii[2] * pixels, placement.radii[3] * pixels};
    if (!placement.clip) {
        return frame;
    }

    frame.clip = toPixels(placement.reshape.apply(*placement.clip));
    const math::Rect2D placedRect = toPixels(placement.reshape.apply(placement.bounds));
    frame.visible = frame.opacity > 0.0F && !placedRect.intersection(frame.clip).isEmpty();
    return frame;
}

// The image of a scene fills the visible area of the screen before its effect places it, so a point of it goes to the same share of the area that the effect gives the image.
NativeViewCompositor::Mapping NativeViewCompositor::mapScene(const core::TransitionEffect::Placement& scene) const {
    const math::Rect2D& screen = engine.getService<graphics::Viewport>().getPixelRect();
    const math::Vec2 scale = scene.area.getSize();
    return {.origin = screen.getMin() * (math::Vec2{1.0F, 1.0F} - scale) + scene.area.getMin() * screen.getSize(), .scale = scale};
}

math::Rect2D NativeViewCompositor::moveWithScene(const math::Rect2D& pixels, const core::TransitionEffect::Placement& scene) const {
    const Mapping moved = mapScene(scene);
    return {moved.origin.x + pixels.x * moved.scale.x, moved.origin.y + pixels.y * moved.scale.y, pixels.width * moved.scale.x, pixels.height * moved.scale.y};
}

void NativeViewCompositor::followScene(platform::NativeViewClient::Frame& frame, const std::optional<core::TransitionEffect::Placement>& scene) const {
    if (!scene) {
        frame.visible = false;
        return;
    }

    if (*scene == core::TransitionEffect::Placement{}) {
        return;
    }

    const Mapping moved = mapScene(*scene);
    const math::Rect2D& screen = engine.getService<graphics::Viewport>().getPixelRect();
    const math::Rect2D shown{screen.x + scene->shown.x * screen.width, screen.y + scene->shown.y * screen.height, scene->shown.width * screen.width, scene->shown.height * screen.height};
    frame.linear = {frame.linear.x * moved.scale.x, frame.linear.y * moved.scale.y, frame.linear.z * moved.scale.x, frame.linear.w * moved.scale.y};
    frame.translation = moved.origin + frame.translation * moved.scale;
    frame.clip = moveWithScene(frame.clip, *scene).intersection(shown);
    frame.opacity *= scene->opacity;
    const math::Rect2D place{frame.translation.x + frame.rect.x * frame.linear.x, frame.translation.y + frame.rect.y * frame.linear.w, frame.rect.width * frame.linear.x, frame.rect.height * frame.linear.w};
    frame.visible = frame.visible && frame.opacity > 0.0F && !place.intersection(frame.clip).isEmpty();
}

bool NativeViewCompositor::collectCovers(const Placed& entry, const Backend& backend) {
    const DisplayList& own = *lists[entry.list].list;
    const math::Rect2D shown = own.getShownRect(own.getEntries()[entry.placement.entry]);
    bool covered = addPaneCovers(entry, shown, backend);
    for (std::size_t list = 0; list < lists.size(); ++list) {
        const std::span<const DisplayList::Entry> entries = lists[list].list->getEntries();
        for (std::size_t index = 0; index < entries.size(); ++index) {
            if (isOver(entry, list, index, entries[index].pane, backend) && !(list == entry.list && isInside(own, index, entry.placement.entry))) {
                covered = addCover(entry, lists[list], index, shown) || covered;
            }
        }
    }

    // A layer over the GUIs takes the pointer where it paints over the view, unless the view keeps every pointer.
    for (const math::Rect2D& painted : layerCovers) {
        const math::Rect2D taken = painted.intersection(shown);
        if (!taken.isEmpty() && !keepsPointers(entry)) {
            addTouchRegion(toPixels(taken));
        }
    }

    return covered;
}

// A pane that stacks over the one of the view covers it wherever it paints, also with paint that belongs to no node, such as a tooltip, a message, the row that the pointer drags or the shade behind a dialog. Only a pane that takes the pointer keeps its area for the GUI, so the view keeps its clicks under a tooltip.
bool NativeViewCompositor::addPaneCovers(const Placed& entry, const math::Rect2D& shown, const Backend& backend) {
    bool covered = false;
    for (const Panes::Id pane : backend.getPanesOver(entry.placement.cut.pane)) {
        covered = covered || backend.isPaintingIn(pane, shown);
        const math::Rect2D taken = backend.getTakenArea(pane).intersection(shown);
        if (!taken.isEmpty() && !keepsPointers(entry)) {
            addTouchRegion(toPixels(taken));
        }
    }

    return covered;
}

bool NativeViewCompositor::keepsPointers(const Placed& entry) const noexcept {
    return entry.placement.exclusive || stacking == platform::NativeViewsClient::Stacking::Above;
}

// The nodes of one pane lie over the view in the order they drew, while a pane that stacks over the one of the view lies over it whatever drew first, such as the menu of a button that drew before the view.
bool NativeViewCompositor::isOver(const Placed& entry, std::size_t list, std::size_t index, std::optional<Panes::Id> pane, const Backend& backend) noexcept {
    const Panes::Id own = entry.placement.cut.pane;
    if (pane && *pane != own) {
        return backend.isPaneOver(*pane, own);
    }

    return list > entry.list || (list == entry.list && index > entry.placement.entry);
}

// A node that takes the pointer over the view keeps the part it covers for the GUI, while a node that lets the pointer through leaves it to the view. A view that keeps every pointer leaves nothing to the GUI.
bool NativeViewCompositor::addCover(const Placed& entry, const Noted& noted, std::size_t index, const math::Rect2D& shown) {
    const DisplayList::Entry& cover = noted.list->getEntries()[index];
    const math::Rect2D covered = noted.list->getShownRect(cover).intersection(shown);
    if (covered.isEmpty()) {
        return false;
    }

    if (cover.ignoresPointer || cover.coverage == PointerCoverage::Pass) {
        return true;
    }

    if (keepsPointers(entry)) {
        logCover(entry, noted, index);
        return true;
    }

    addTouchRegion(toPixels(covered));
    return true;
}

// A part of a node, such as the press area of a button, lies inside the region of its node, so the platform tests each place of the GUI once.
void NativeViewCompositor::addTouchRegion(const math::Rect2D& pixels) {
    const auto holds = [&pixels](const HaylenRect& region) { return math::Rect2D(region.x, region.y, region.width, region.height).contains(pixels); };
    if (std::ranges::none_of(touchRegions, holds)) {
        touchRegions.push_back(core::ContractValues::toC(pixels));
    }
}

// The overlay spans the whole pixels of the part of the view that shows, and its canvas maps the units of the UI onto those pixels as the window does.
void NativeViewCompositor::drawOverlay(std::size_t index, std::uint32_t layer, const math::Rect2D& pixels, const Backend::Cut& cut, const core::TransitionEffect::Placement& scene, graphics2d::Renderer2D& renderer, Backend& backend) {
    const math::Vec2 low{std::floor(pixels.getMin().x), std::floor(pixels.getMin().y)};
    const math::Vec2 high{std::ceil(pixels.getMax().x), std::ceil(pixels.getMax().y)};
    const math::Rect2D area = math::Rect2D::fromMinMax(low, high);
    if (area.isEmpty()) {
        return;
    }

    try {
        if (index == overlays.size()) {
            overlays.push_back({.client = views.openOverlay(destination.output)});
        }

        Overlay& overlay = overlays[index];
        overlay.client.update({.rect = area, .layer = layer, .visible = true});
        overlay.layer = layer;
        overlay.shown = true;
        const gpu::Surface surface = platform::ContractOutputs::read(overlay.client.getSurface());
        gpu::Device& gpu = engine.getGraphics().getGpu();
        if (overlay.surface == 0) {
            overlay.surface = gpu.addSurface(surface);
        } else if (surface.size != overlay.surfaceSize) {
            gpu.resizeSurface(overlay.surface, surface.size);
        }

        overlay.surfaceSize = surface.size;
        const int width = static_cast<int>(area.width);
        const int height = static_cast<int>(area.height);
        if (!overlay.target.isValid() || overlay.target.getWidth() != width || overlay.target.getHeight() != height) {
            overlay.target = engine.getGraphics().createRenderTarget(width, height, {.filter = graphics::Texture::Filter::Nearest}, {.announcesLoss = false});
        }
    } catch (const core::ContractError& error) {
        overlaysFailed = true;
        core::Log::error("The platform could not open an overlay over a native view, so the content of the GUI over native views stays under them. {}", error.what());
        return;
    }

    Overlay& overlay = overlays[index];
    graphics2d::Camera2D camera;
    camera.anchor = graphics2d::Camera2D::Anchor::TopLeft;
    const Mapping moved = mapScene(scene);
    const math::Vec2 origin = moved.origin + mapping.origin * moved.scale;
    const math::Vec2 scale = mapping.scale * moved.scale;
    camera.position = {(area.x - origin.x) / scale.x, (area.y - origin.y) / scale.y};
    camera.setZoom(scale);
    renderer.beginTarget(overlay.target, camera, {.clear = math::Color::transparent(), .debugDrawings = false});
    backend.replayFrom(renderer, cut);
    if (scene.opacity < 1.0F) {
        renderer.drawRect(renderer.getCanvasBounds(), math::Color::black().withAlpha(1.0F - scene.opacity), {.blend = graphics::BlendMode::Type::Erase});
    }

    engine.getFrameComposer().present(overlay.target, overlay.surface, area.getSize(), math::Color::transparent(), true);
}

void NativeViewCompositor::hideOverlays(std::size_t used) {
    for (std::size_t index = used; index < overlays.size(); ++index) {
        Overlay& overlay = overlays[index];
        if (!overlay.shown) {
            continue;
        }

        overlay.shown = false;
        try {
            overlay.client.update({.layer = overlay.layer, .visible = false});
        } catch (const core::ContractError& error) {
            overlaysFailed = true;
            core::Log::error("The platform could not hide an overlay over a native view. {}", error.what());
        }
    }
}

bool NativeViewCompositor::isInside(const DisplayList& list, std::size_t entry, std::size_t outer) noexcept {
    const std::span<const DisplayList::Entry> entries = list.getEntries();
    std::int32_t parent = entries[entry].parent;
    while (parent != DisplayList::kNone) {
        if (static_cast<std::size_t>(parent) == outer) {
            return true;
        }

        parent = entries[static_cast<std::size_t>(parent)].parent;
    }

    return false;
}

// An exclusive view keeps every pointer, so a node over it would take none there, which development logs once for each view.
void NativeViewCompositor::logCover(const Placed& entry, const Noted& noted, std::size_t index) {
    const std::shared_ptr<PlatformView> view = entry.view.lock();
    if (!logsCovers || view == nullptr || std::ranges::find(loggedCovers, view->getId()) != loggedCovers.end()) {
        return;
    }

    loggedCovers.push_back(view->getId());
    const Component* cover = noted.table != nullptr ? noted.table->find(noted.list->getEntries()[index].node) : nullptr;
    core::Log::warning("The view of {} is exclusive, but {} draws over it and takes no pointer there. Move that node off the view or turn \"exclusive\" off.", describe(entry.node), describe(cover));
}

std::string NativeViewCompositor::describe(const Component* node) {
    if (node == nullptr) {
        return "a node";
    }

    if (node->getId().empty()) {
        return "a \"" + std::string(node->getKind()) + "\" node";
    }

    return "the node \"" + node->getId() + "\"";
}

} // namespace haylen::ui
