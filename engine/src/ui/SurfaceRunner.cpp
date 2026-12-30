#include "ui/SurfaceRunner.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <tuple>
#include <utility>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/localization/CatalogsClient.hpp"
#include "haylen/platform/InputClock.hpp"
#include "haylen/platform/Output.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/text/TextPlugin.hpp"
#include "haylen/ui/DragSession.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/GuiHandover.hpp"
#include "haylen/ui/ImageLibrary.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/viewport/ScalingPolicy.hpp"
#include "ui/AccessibilityActions.hpp"
#include "ui/ClearScope.hpp"
#include "ui/SurfaceProjection.hpp"
#include "ui/editing/TextSession.hpp"
#include "ui/native/NativeViewCompositor.hpp"

namespace haylen::ui {

// The native views of a surface of an output lie in the window of the output, and a surface of a render target, which no window holds, shows them only as pictures.
SurfaceRunner::SurfaceRunner(core::Engine& engine, std::shared_ptr<Surface> shown, core::Lifetime owner, DragSession& drag, GuiInspector& inspector, const Context::Sources& sources, const Theme& theme, Views views) : surface(std::move(shown)), lifetime(std::move(owner)), accessibility(engine.getAccessibility()), backend(panes, engine.getWindow(), engine.getSystem()), focus(drag, panes, items), guiLayer(std::make_shared<GuiLayer>(backend, focus)), router(layers) {
    layers.add(guiLayer);
    context = std::make_unique<Context>(backend, focus, drag, items, inspector, engine.findClient<localization::CatalogsClient>(), engine.getService<input::Input>(), engine.getJobs(), sources, engine.getService<text::TextPlugin>().getRegistry());
    context->setTheme(theme);
    const std::shared_ptr<platform::Output>& output = surface->getOutput();
    const NativeViewCompositor::Destination destination = output ? NativeViewCompositor::Destination{.kind = NativeViewCompositor::Destination::Kind::Output, .output = output->getId()} : NativeViewCompositor::Destination{.kind = NativeViewCompositor::Destination::Kind::Target};
    nativeViews = std::make_unique<NativeViewCompositor>(engine, views.service, destination, views.numbers);
    context->setNativeViews(nativeViews.get());
    backend.getTextSession().setOnWindow(false);
    textHandlesView = std::make_unique<TextHandlesView>(*context, *guiLayer, backend.getTextSession(), engine.getSystem().getInfo().os);
    textEditMenuView = std::make_unique<TextEditMenuView>(*context, *guiLayer, backend.getTextSession());
    updateViewport();
    backend.setInputClock([&engine] { return engine.getInputTime(); });
    surface->inputClock = [&engine] { return engine.getInputTime(); };
}

// The app may keep the surface longer than the UI that showed it.
SurfaceRunner::~SurfaceRunner() {
    surface->inputClock = &platform::InputClock::now;
}

// The design units of a surface are its UI units, so the places that its GUIs tell the app, such as those of their events, are the ones that the app hands it.
void SurfaceRunner::updateViewport() {
    const math::Vec2 pixels = surface->getPixelSize();
    const float scale = surface->getPixelDensity();
    const math::Rect2D safe = surface->getSafeRect();
    const math::Vec2 size = surface->getSize();
    const math::Insets insets{.left = safe.x * scale, .top = safe.y * scale, .right = (size.x - safe.getRight()) * scale, .bottom = (size.y - safe.getBottom()) * scale};
    viewport.update(pixels, size, viewport::ScalingPolicy::Stretch, insets);
    router.setMapping(&viewport, {}, backend.getScale());
}

// The pointer of an output arrives in its points, which the viewport of the surface takes in pixels.
void SurfaceRunner::queuePointer(const platform::Event& input) {
    const float scale = surface->getPixelDensity();
    platform::Event scaled = input;
    scaled.position = scaled.position * scale;
    scaled.delta = scaled.delta * scale;
    for (platform::TouchPoint& touch : scaled.touches) {
        touch.position = touch.position * scale;
    }

    router.queue(scaled);
}

void SurfaceRunner::queue(const platform::Event& input) {
    router.queue(input);
}

void SurfaceRunner::handleInput() {
    router.handleQueued();
    surface->takePointers(pointers);
    for (const PointerEvent& pointer : pointers) {
        static_cast<void>(handlePointer(pointer));
    }

    guiLayer->advance(elapsed);
}

bool SurfaceRunner::handlePointer(const PointerEvent& event) {
    PointerEvent pointer = event;
    pointer.framebufferPosition = pointer.position * surface->getPixelDensity();
    pointer.time = elapsed;
    if (pointer.inputTime == 0.0) {
        pointer.inputTime = platform::InputClock::toSeconds(surface->inputClock());
    }

    return router.handle(pointer);
}

// A surface that does not hold the keys reads the navigation of the player as idle, so only its pointers move its focus.
void SurfaceRunner::beginFrame(core::Engine& engine, const Frame& frame, bool holdsKeys) {
    drawing = surface->isVisible() && surface->getTarget().isValid();
    keys = holdsKeys;
    if (!drawing) {
        context->getDrag().leave(backend);
        return;
    }

    updateViewport();
    elapsed = frame.elapsed;
    const NavigationInput& navigation = holdsKeys ? frame.navigation : idle;
    const input::Input& devices = engine.getService<input::Input>();
    items.beginFrame();
    router.handleActions(navigation);
    guiLayer->beginFrame(frame.delta, viewport, devices, navigation, router);
    guiLayer->trackPointer(backend.getPointer().getPosition(), backend.getPointer().isFingerLike());
    focus.setLongPressDuration(frame.gestures.longPressDuration);
    router.setTime(frame.elapsed);

    context->setTextScale(frame.textCurve);
    context->setSystemConditions(frame.conditions);
    context->noticeScreen(backend.getDensity(), backend.getPointsPerUnit());
    context->setTouchTarget(frame.touchTarget);
    GuiLayer::Settings gestures = frame.gestures;
    gestures.touchTarget = context->getTouchTarget();
    guiLayer->configure(backend.getPointsPerUnit(), gestures);
    context->beginFrame(frame.elapsed, frame.delta);
    context->setBaseWriting(frame.direction, std::string(frame.language));
    focus.update(navigation, backend.getKeys(), guiLayer->getWithheldActions(), devices.getLastDevice(), engine.getWindow().hasPointerDevice(), backend.getPointer());
}

void SurfaceRunner::beginTree(bool describing) {
    const std::shared_ptr<platform::Output>& output = surface->getOutput();
    const bool wanted = output ? accessibility.isOutputTreeWanted(output->getId()) : describing;
    AccessibilityTree& tree = context->getAccessibility();
    tree.setEnabled(drawing && wanted && !surface->isDecorative());
    tree.beginFrame();
}

void SurfaceRunner::layoutAhead(const GuiHost& host, ImageLibrary& images) {
    if (!drawing) {
        return;
    }

    const LayoutEnvironment now = LayoutEnvironment::read(*context);
    if (std::exchange(environment, now) == now) {
        return;
    }

    const ClearScope scope(drawn);
    collectGuis(host);
    for (const std::shared_ptr<const GuiHost::Mounted>& entry : drawn) {
        Gui& gui = *entry->gui;
        if (host.isMounted(gui) && gui.isVisible()) {
            gui.takeChanges();
            const std::uint64_t waitsBefore = images.getWaits();
            gui.layoutAhead(*context, getArea(gui));
            static_cast<void>(images.keepsWaiting(gui, waitsBefore));
        }
    }
}

void SurfaceRunner::collectGuis(const GuiHost& host) {
    drawn.clear();
    for (const std::shared_ptr<GuiHost::Mounted>& entry : host.getGuis()) {
        if (entry->surface == surface.get()) {
            drawn.push_back(entry);
        }
    }
}

math::Rect2D SurfaceRunner::getArea(const Gui& gui) const {
    return gui.getPlacement() == Placement::Screen ? backend.getDisplayRect() : backend.getSafeRect();
}

// The target of an output goes away when the output closes, which a frame that began before may find. The scripts of the GUIs may unmount others or close the surface, so a GUI that is gone draws nothing.
void SurfaceRunner::draw(const GuiHost& host, ImageLibrary& images, graphics2d::Renderer2D& renderer) {
    if (!drawing || !surface->getTarget().isValid()) {
        return;
    }

    collectGuis(host);
    std::ranges::sort(drawn, [](const std::shared_ptr<const GuiHost::Mounted>& lhs, const std::shared_ptr<const GuiHost::Mounted>& rhs) { return std::tie(lhs->layer, lhs->order) < std::tie(rhs->layer, rhs->order); });

    // Collections bind their cells before anything draws, where Lua may run.
    for (const std::shared_ptr<const GuiHost::Mounted>& entry : drawn) {
        if (entry->gui->isVisible() && host.isMounted(*entry->gui)) {
            entry->gui->prepare(*context);
        }
    }

    if (!surface->getTarget().isValid()) {
        drawn.clear();
        return;
    }

    backend.noticeSafeArea(viewport);
    nativeViews->beginFrame();
    guiLayer->beginShowing();
    focus.beginDraw();
    context->beginPane({.id = kGuisPane, .area = backend.getDisplayRect()});
    for (const std::shared_ptr<const GuiHost::Mounted>& entry : drawn) {
        if (!host.isMounted(*entry->gui)) {
            continue;
        }

        const math::Rect2D area = getArea(*entry->gui);
        context->pushId(entry->gui.get());
        const std::uint64_t waitsBefore = images.getWaits();
        entry->gui->draw(*context, area);
        context->popId();
        static_cast<void>(images.keepsWaiting(*entry->gui, waitsBefore));
        guiLayer->show(entry->gui, std::nullopt, false);
    }

    drawn.clear();

    textHandlesView->draw(backend.getLiftedSafeRect());
    textEditMenuView->draw(backend.getLiftedSafeRect());
    context->endPane();
    focus.endDraw();
    guiLayer->endShowing(context->getFrame());
    AccessibilityTree& tree = context->getAccessibility();
    if (tree.isEnabled()) {
        tree.endFrame(keys ? focus.getFocusedTarget() : 0);
        publishTree();
    } else {
        endTree();
    }

    backend.renderInto(renderer, surface->getTarget(), surface->getClearColor());

    // The views lie in the pixels of the target, which the UI units of the surface map onto by its scale.
    const float scale = surface->getPixelDensity();
    nativeViews->publish({.origin = {}, .scale = {scale, scale}}, renderer, backend);
}

void SurfaceRunner::publishTree() {
    const std::shared_ptr<platform::Output>& output = surface->getOutput();
    if (!output) {
        return;
    }

    const float scale = surface->getPixelDensity();
    const std::span<platform::AccessibilityElement> elements = context->getAccessibility().getElements();
    for (platform::AccessibilityElement& element : elements) {
        element.bounds = {element.bounds.x * scale, element.bounds.y * scale, element.bounds.width * scale, element.bounds.height * scale};
        element.box = {element.box.x * scale, element.box.y * scale, element.box.width * scale, element.box.height * scale};
        element.offset = element.offset * scale;
    }

    accessibility.publishOutput(output->getId(), elements, context->getAccessibility().getFocused());
    publishedOutput = output->getId();
}

void SurfaceRunner::endTree() {
    if (const std::optional<std::uint32_t> output = std::exchange(publishedOutput, std::nullopt)) {
        accessibility.endOutput(*output);
    }
}

bool SurfaceRunner::perform(const platform::Accessibility::Request& request) {
    return AccessibilityActions::perform(request, {.tree = context->getAccessibility(), .focus = focus, .text = backend.getTextSession(), .router = router, .layer = *guiLayer, .rightToLeft = context->isRightToLeft()});
}

// A box of a surface that shows on a curve covers on the screen what a row of points along its edges covers, and one that shows nowhere has no box.
std::optional<math::Rect2D> SurfaceRunner::mapBox(const math::Rect2D& box, const Backend& screenBackend) const {
    std::optional<math::Rect2D> covered{};
    for (int step = 0; step <= kMapSteps; ++step) {
        const float x = box.x + box.width * static_cast<float>(step) / static_cast<float>(kMapSteps);
        for (const float y : {box.y, box.getBottom()}) {
            const std::optional<math::Vec2> shown = surface->getScreenMap()({x, y});
            if (!shown) {
                continue;
            }

            const math::Vec2 place = screenBackend.toUi(*shown);
            const math::Vec2 min = covered ? covered->getMin() : place;
            const math::Vec2 max = covered ? covered->getMax() : place;
            covered = math::Rect2D::fromMinMax({std::min(min.x, place.x), std::min(min.y, place.y)}, {std::max(max.x, place.x), std::max(max.y, place.y)});
        }
    }

    return covered;
}

// The corners come in the design coordinates of the screen, and the elements of the surface lie in its UI units, so each box goes through the perspective of the corners into the UI coordinates of the screen.
void SurfaceRunner::showOnScreen(AccessibilityTree& screen, const Backend& screenBackend) const {
    AccessibilityTree& tree = context->getAccessibility();
    if (!tree.isEnabled()) {
        return;
    }

    if (surface->getScreenMap()) {
        for (const platform::AccessibilityElement& element : tree.getElements()) {
            const std::optional<math::Rect2D> box = mapBox(element.box, screenBackend);
            const std::optional<math::Rect2D> bounds = mapBox(element.bounds, screenBackend);
            if (box && bounds) {
                screen.adopt(element, *box, *bounds);
            }
        }

        return;
    }

    const std::optional<std::array<math::Vec2, 4>>& corners = surface->getScreenCorners();
    if (!corners) {
        return;
    }

    const std::array<math::Vec2, 4> shown{screenBackend.toUi((*corners)[0]), screenBackend.toUi((*corners)[1]), screenBackend.toUi((*corners)[2]), screenBackend.toUi((*corners)[3])};
    const std::optional<SurfaceProjection> projection = SurfaceProjection::make(surface->getSize(), shown);
    if (!projection) {
        return;
    }

    for (const platform::AccessibilityElement& element : tree.getElements()) {
        screen.adopt(element, projection->map(element.box), projection->map(element.bounds));
    }
}

void SurfaceRunner::showTheme(const Theme& theme, const Theme::Changes& changes, ComponentRegistry& components) {
    context->setTheme(theme);
    context->changeTheme(changes, components);
}

bool SurfaceRunner::isMoving() const {
    if (!surface->isVisible()) {
        return false;
    }

    return surface->hasPointers() || context->isFrameRequested() || router.hasQueued() || guiLayer->isAnimating();
}

bool SurfaceRunner::isUsingKeyboard() const {
    return router.isUsingKeyboard();
}

void SurfaceRunner::forget(const Gui& gui) {
    focus.forget(gui);
}

} // namespace haylen::ui
