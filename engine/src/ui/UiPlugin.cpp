#include "haylen/ui/UiPlugin.hpp"

#include <algorithm>
#include <cstddef>
#include <exception>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>

#include "core/EmbeddedFiles.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/SceneView.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/debug/ProfileScope.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureAssetOptions.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/ActionMap.hpp"
#include "haylen/input/ActionMaps.hpp"
#include "haylen/input/AppTextField.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/input/PointerEmulation.hpp"
#include "haylen/input/VirtualInput.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/localization/Catalog.hpp"
#include "haylen/math/Easing.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/platform/TextCurve.hpp"
#include "haylen/platform/Theme.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/TextPlugin.hpp"
#include "haylen/text/TrueTypeFont.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/GuiAnchor.hpp"
#include "haylen/ui/ImageLibrary.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/Screen.hpp"
#include "haylen/ui/layers/GuiLayer.hpp"
#include "haylen/ui/style/BorderSide.hpp"
#include "haylen/ui/style/BoxStyle.hpp"
#include "haylen/ui/style/ComponentStyle.hpp"
#include "haylen/ui/style/Corners.hpp"
#include "haylen/ui/style/Edges.hpp"
#include "haylen/ui/style/Effects.hpp"
#include "haylen/ui/style/Shadow.hpp"
#include "haylen/ui/style/TextStyle.hpp"
#include "ui/GuiHost.hpp"
#include "ui/MessageView.hpp"
#include "ui/PresentationView.hpp"
#include "ui/SoundLibrary.hpp"
#include "ui/components/BuiltInComponents.hpp"
#include "ui/editing/TextEditMenuView.hpp"
#include "ui/editing/TextHandlesView.hpp"
#include "ui/editing/TextSession.hpp"
#include "ui/layers/DebugLayer.hpp"
#include "ui/layers/ImGuiLayer.hpp"

namespace haylen::ui {

void UiPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.ui");
    definition.setName("UI");
    definition.provide(*this);
    definition.hook<&UiPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&UiPlugin::handleInput>(core::Stages::kInput);
    definition.hook<&UiPlugin::beginFrame>(core::Stages::kPreUpdate);
    definition.hook<&UiPlugin::update>(core::Stages::kUpdate);
    definition.hook<&UiPlugin::render>(core::Stages::kRender);
    definition.hook<&UiPlugin::renderUi>(core::Stages::kUi);
    definition.hook<&UiPlugin::endFrame>(core::Stages::kEndFrame);
}

UiPlugin::UiPlugin() {
    for (ui::Theme theme : {ui::Theme::dark(), ui::Theme::light(), ui::Theme::darkHighContrast(), ui::Theme::lightHighContrast(), ui::Theme::debug()}) {
        const std::string name = theme.getName();
        themes.emplace(name, std::move(theme));
    }
}

UiPlugin::~UiPlugin() = default;

ui::ComponentRegistry& UiPlugin::getComponents() const {
    if (!components) {
        throw std::logic_error("The kinds of UI nodes exist once the UI plugin started.");
    }

    return *components;
}

void UiPlugin::start(core::Engine& engine) {
    engine.getTypes().add<GuiMounted>();
    engine.getTypes().add<GuiUnmounted>();
    engine.getTypes().add<ui::Edges>();
    engine.getTypes().add<ui::Corners>();
    engine.getTypes().add<ui::BorderSide>();
    engine.getTypes().add<ui::Shadow>();
    engine.getTypes().add<ui::BoxStyle>();
    engine.getTypes().add<ui::TextStyle>();
    engine.getTypes().add<ui::Effects>();
    components = std::make_unique<ui::ComponentRegistry>(engine.getTypes());
    ui::BuiltInComponents::registerAll(*components);
    owner = &engine;

    // Dear ImGui hears input only through its layer, at the order of the GUIs of the app, and the debug tools draw on top of every layer.
    imguiLayer = std::make_shared<ui::ImGuiLayer>(panes, engine.getGraphics(), engine.getWindow(), engine.getSystem(), core::EmbeddedFiles::getDefaultFont(), core::EmbeddedFiles::getMonospaceFont());
    imguiLayer->setActionAnswer([this](ui::NavigationInput::Action action) { return answers(action); });
    backend = &imguiLayer->getBackend();
    guiLayer = std::make_shared<ui::GuiLayer>(*imguiLayer, focus);
    debugLayer = std::make_shared<ui::DebugLayer>(*guiLayer, *backend);
    layers.add(imguiLayer);
    layers.add(guiLayer);
    layers.add(debugLayer);
    router.setMapping(&engine.getService<graphics::Viewport>(), backend->getOrigin(), backend->getScale());

    // The UI follows the focus of the window and the on-screen keyboard before the listeners of the app hear of them.
    core::EventBus& bus = engine.getEvents();
    const core::EventBus::Options first{.priority = core::EventBus::kBeforeApp};
    listeners.add(bus.on<core::Engine::WindowFocusGained>([this](const core::Engine::WindowFocusGained&, core::EventBus::Event&) { imguiLayer->setFocused(true); }, first));
    listeners.add(bus.on<core::Engine::WindowFocusLost>([this](const core::Engine::WindowFocusLost&, core::EventBus::Event&) { imguiLayer->setFocused(false); }, first));
    listeners.add(bus.on<core::Engine::KeyboardShown>([this](const core::Engine::KeyboardShown& keyboard, core::EventBus::Event&) { imguiLayer->setKeyboardArea({keyboard.x, keyboard.y, keyboard.width, keyboard.height}); }, first));
    listeners.add(bus.on<core::Engine::KeyboardHidden>([this](const core::Engine::KeyboardHidden&, core::EventBus::Event&) { imguiLayer->setKeyboardArea({}); }, first));
    listeners.add(bus.on<core::Engine::PackageChanged>([this, &engine](const core::Engine::PackageChanged& changed, core::EventBus::Event&) { reloadChangedFiles(engine, changed.paths); }, first));

    // The UI takes the back before the app hears it, while a popup is open or the navigation can go back.
    // clang-format off
    listeners.add(bus.on<core::Engine::BackRequested>([this](const core::Engine::BackRequested&, core::EventBus::Event& event) {
        if (isTakingBack()) {
            event.consume();
        }
    }, first));
    // clang-format on

    // The UI hears the input of the player in the order of the plugins, before the scenes, and the router hands it to the layers in the stage of the input.
    listeners.add(engine.getService<input::Input>().listen([this](const platform::Event& input) { event(input); }, getLifetime()));

    safeAreaVisible = engine.getConfig().debug.showSafeArea;
    scaling = engine.getConfig().uiScaling;
    // clang-format off
    images = std::make_unique<ui::ImageLibrary>(engine.getAssets(), engine.getGraphics(), engine.getJobs());
    sounds = std::make_unique<ui::SoundLibrary>(engine.getAssets(), engine.getService<haylen::audio::Audio>().getMixer());
    text::FontLibrary& library = engine.getService<text::FontLibrary>();
    ui::Context::Sources sources{
        .images = [this](std::string_view path, float scale) { return images->getTexture(path, getTheme().getImageFilter(), scale); },
        .imageSizes = [this](std::string_view path) { return images->getSize(path, getTheme().getImageFilter()); },
        .fonts = [&library](std::string_view name) { return library.findFamily(name); },
        .themes = [this](std::string_view name) { return findTheme(name); },
        .textures = [this](std::string_view path, graphics::Texture::Options options) { return images->getTexture(path, options.filter, 1.0F); },
        .sounds = [this](ui::Theme::Sound role, const ui::Theme::Cue& cue) { sounds->play(role, cue, elapsed); },
        .soundFiles = [this](std::string_view path) { sounds->load(path); },
    };
    context = std::make_unique<ui::Context>(*backend, focus, drag, items, engine.getService<localization::Catalog>(), engine.getService<input::Input>(), std::move(sources), engine.getService<haylen::text::TextPlugin>().getRegistry());
    // clang-format on

    for (const auto& [name, theme] : themes) {
        sounds->load(theme);
    }

    // ImGui starts with the faces of the fonts that the engine embeds, which are the fonts of the two families that the library always holds.
    shownFamilies.emplace(ui::Backend::kDefaultFontName, ShownFamily{.family = library.getDefaultFamily(), .revision = library.getDefaultFamily()->getRevision()});
    shownFamilies.emplace(ui::Backend::kMonospaceFontName, ShownFamily{.family = library.getMonospaceFamily(), .revision = library.getMonospaceFamily()->getRevision()});

    setTheme(themeName);
    navigation = std::make_unique<ui::Navigation>(engine, *this);
    presentationView = std::make_unique<ui::PresentationView>(*backend, *context, *guiLayer);
    textHandlesView = std::make_unique<ui::TextHandlesView>(*context, *guiLayer, backend->getTextSession(), engine.getSystem().getInfo().os);
    textEditMenuView = std::make_unique<ui::TextEditMenuView>(*context, *guiLayer, backend->getTextSession());
    messageView = std::make_unique<ui::MessageView>(*context, *guiLayer, engine.getAccessibility());
    host = std::make_unique<ui::GuiHost>(ui::GuiHost::Parts{
        .context = *context,
        .backend = *backend,
        .focus = focus,
        .navigation = *navigation,
        .images = *images,
        .presentationView = *presentationView,
        .textHandlesView = *textHandlesView,
        .textEditMenuView = *textEditMenuView,
        .messageView = *messageView,
        .layers = layers,
        .guiLayer = *guiLayer,
        .debugLayer = *debugLayer,
    });
    // clang-format off
    focus.setBackHandler([this] {
        if (!navigation->canGoBack()) {
            return false;
        }

        backRequested = true;
        return true;
    });
    // clang-format on
}

void UiPlugin::stop(core::Engine& engine) {
    listeners.clear();
    if (context) {
        context->releaseControls(engine.getService<input::VirtualInput>());
    }

    engine.getService<input::Input>().setPointerCaptured(false);
    engine.getService<input::Input>().setControlAreas({});
    engine.getService<input::ActionMaps>().setCapture({});

    // Pending image and sound loads finish into libraries that no longer exist, so they drop their result.
    images.reset();
    sounds.reset();
    themeFiles.clear();
    shownFamilies.clear();
    libraryRevision.reset();
    changedFonts.clear();

    // No GUI is left to report events, and listeners holding functions of scripts let go before their runtime closes.
    if (navigation) {
        navigation->closeAll();
        navigation.reset();
    }

    focus.setBackHandler({});
    backRequested = false;
    presentationView.reset();
    textEditMenuView.reset();
    textHandlesView.reset();
    messageView.reset();
    if (host) {
        for (const ui::GuiHost::Mounted& entry : host->getGuis()) {
            (void)entry.gui->detach();
        }
    }

    host.reset();
    events.clear();
    context.reset();
    router.reset();
    layers.clear();
    debugLayer.reset();
    guiLayer.reset();
    backend = nullptr;
    imguiLayer.reset();
    engine.getService<input::AppTextField>().setTakenOver(false);
    owner = nullptr;
}

ui::Backend& UiPlugin::getBackend() {
    if (!backend) {
        throw std::logic_error("The UI plugin has not started.");
    }

    return *backend;
}

void UiPlugin::addLayer(std::shared_ptr<ui::Layer> layer, core::Lifetime lifetime) {
    if (owner == nullptr) {
        throw std::logic_error("The UI plugin has not started.");
    }

    layers.add(std::move(layer), std::move(lifetime));
    owner->requestRedraw();
}

bool UiPlugin::removeLayer(const ui::Layer& layer) {
    if (&layer == imguiLayer.get() || &layer == guiLayer.get()) {
        throw std::invalid_argument("The layers of the GUIs of the app stay in the layer stack while the UI runs.");
    }

    if (&layer == debugLayer.get()) {
        throw std::invalid_argument("The layer of the debug tools stays in the layer stack while the UI runs.");
    }

    const bool removed = layers.remove(layer);
    if (removed && owner != nullptr) {
        owner->requestRedraw();
    }

    return removed;
}

const ui::GuiLayer& UiPlugin::getGuiLayer() const {
    if (!guiLayer) {
        throw std::logic_error("The UI plugin has not started.");
    }

    return *guiLayer;
}

ui::DebugLayer& UiPlugin::getDebugLayer() {
    if (!debugLayer) {
        throw std::logic_error("The UI plugin has not started.");
    }

    return *debugLayer;
}

void UiPlugin::event(const platform::Event& input) {
    router.queue(input);
}

// The layers whose owner ended leave before the input reaches them, and the input of every frame reaches the layers, a frame that draws nothing included, as it reaches the game.
void UiPlugin::handleInput(core::Engine&, const core::Plugin::StageContext&) {
    layers.removeEnded();
    router.handleQueued();
    guiLayer->advance(elapsed);
}

ui::Navigation& UiPlugin::getNavigation() {
    if (!navigation) {
        throw std::logic_error("The UI plugin has not started.");
    }

    return *navigation;
}

ui::ImageLibrary& UiPlugin::getImages() {
    return *images;
}

ui::Context& UiPlugin::getContext() {
    if (!context) {
        throw std::logic_error("The UI plugin has not started.");
    }

    return *context;
}

void UiPlugin::beginFrame(core::Engine& engine, const core::Plugin::StageContext&) {
    // The UI runs a frame of ImGui only when the frame draws, since ImGui lets go of the windows that a frame leaves out, and with them the focus that the remote of a TV moves on from, such as while native UI covers the app.
    if (!engine.isDrawing()) {
        return;
    }

    syncFonts(engine);
    replaceChangedFonts();

    // The UI keeps real time, so menus still animate while the time scale pauses the world.
    const auto delta = static_cast<float>(engine.getClock().getUnscaledDelta());
    elapsed += delta;
    drawBegun = false;
    currentDrawn = false;
    host->beginFrame();
    items.beginFrame();
    navigationInput.update(*engine.getService<input::ActionMaps>().getDefault(), engine.getService<input::Input>(), engine.getService<input::VirtualInput>(), guiLayer->getHeldKeys(), engine.isHalted() || engine.getService<core::SceneManager>().isInputBlocked(), focus.getOwner() == ui::FocusNavigator::Owner::PlayArea);
    const graphics::Viewport& viewport = engine.getService<graphics::Viewport>();
    const math::Vec2 pixelsPerUnit = viewport.getPixelsPerUnit();
    backend->setScale(scaling.resolve(std::min(pixelsPerUnit.x, pixelsPerUnit.y), engine.getWindow().getDpiScale(), viewport.getVisibleRect().getSize()));

    // The UI follows the accessibility settings of the system: its theme switches with the contrast, the transparency and the colors the system forces, and its text scales along the curve of the system unless the app set a scale.
    const platform::AccessibilitySettings& settings = engine.getAccessibility().getSettings();
    const std::optional<platform::SystemColors>& forced = forcedColors ? forcedColors : settings.forcedColors;
    motionReduced = settings.reducedMotion;
    if (settings.highContrast != shownHighContrast || settings.reducedTransparency != shownOpaque || forced != shownForcedColors) {
        applyTheme({.highContrast = settings.highContrast, .reducedTransparency = settings.reducedTransparency, .forcedColors = forced}, {});
    }

    advanceThemeMotion(delta);
    context->setTextScale(textScale ? platform::TextCurve::uniform(*textScale) : settings.textCurve);
    const ui::StyleKey forcing = shownForcedColors ? ui::StyleKey::of(ui::StyleKey::Condition::ForcedColors) : ui::StyleKey();
    context->setSystemConditions(getSystemConditions(engine) | forcing);
    router.handleActions(navigationInput);
    imguiLayer->beginFrame(delta, viewport, engine.getService<input::Input>(), navigationInput, router);
    guiLayer->trackPointer(backend->getPointer().getPosition(), backend->getPointer().isTouch());
    context->noticeScreen(backend->getDensity(), backend->getPointsPerUnit());
    router.setMapping(&viewport, backend->getOrigin(), backend->getScale());
    router.setTime(elapsed);

    guiLayer->configure(backend->getPointsPerUnit(), getTheme().getMetric(ui::Theme::Metric::LongPressDuration));
    if (backend->getPointsPerUnit() != styledPoints) {
        styledPoints = backend->getPointsPerUnit();
        getTheme().applyTo(ImGui::GetStyle(), styledPoints);
    }

    noticeLayoutSources();
    context->beginFrame(elapsed, delta);
    images->beginFrame();

    // Text reads in the current language, and an automatic direction takes the one that language declares.
    const localization::Catalog& catalog = engine.getService<localization::Catalog>();
    const bool known = !catalog.getLanguage().empty();
    const text::Direction resolved = direction == text::Direction::Auto ? (known ? catalog.getDirection(catalog.getLanguage()) : text::Direction::LeftToRight) : direction;
    context->setBaseWriting(resolved, catalog.getLanguage());
    focus.update(navigationInput, imguiLayer->getWithheldActions(), engine.getService<input::Input>().getLastDevice(), engine.getWindow().hasPointerDevice(), backend->getPointer());

    // The actions of screen readers reach the elements of the last frame, which the tree forgets once it starts the elements of this one.
    platform::Accessibility& accessibility = engine.getAccessibility();
    ui::AccessibilityTree& tree = context->getAccessibility();
    accessibility.takeRequests(accessibilityRequests);

    for (const platform::Accessibility::Request& request : accessibilityRequests) {
        perform(request);
    }

    tree.setEnabled(accessibility.isTreeWanted());
    tree.beginFrame();
}

// A button that takes no focus hears its press while it draws, and the actions on the other elements reach their focus targets. A selection and a new text reach a field as it draws next, as a value that the system filled into it does.
void UiPlugin::perform(const platform::Accessibility::Request& request) {
    using Element = platform::AccessibilityElement;
    ui::AccessibilityTree& tree = context->getAccessibility();
    if (tree.performProvided(request.element, request.action)) {
        return;
    }

    if (request.action == Element::Activate && tree.press(request.element)) {
        return;
    }

    const std::optional<ItemStack::Id> target = tree.findTarget(request.element);
    if (!target) {
        return;
    }

    const ui::FocusDirection increase = context->isRightToLeft() ? ui::FocusDirection::Left : ui::FocusDirection::Right;
    const ui::FocusDirection decrease = context->isRightToLeft() ? ui::FocusDirection::Right : ui::FocusDirection::Left;
    switch (request.action) {
    case Element::Focus:
        (void)focus.focusTarget(*target);
        break;
    case Element::Activate:
        (void)focus.pressTarget(*target);
        break;
    case Element::Increment:
        (void)focus.stepTarget(*target, increase);
        break;
    case Element::Decrement:
        (void)focus.stepTarget(*target, decrease);
        break;
    case Element::SetSelection:
        backend->getTextSession().requestSelection(*target, request.selectionStart, request.selectionEnd);
        break;
    case Element::ReplaceText:
        backend->getTextSession().requestReplacement({.field = *target, .start = request.selectionStart, .end = request.selectionEnd, .text = request.text});
        break;
    }
}

// The tree goes to the platform once every plugin drew its UI, so the windows of the debug tools join the GUIs of the app in it. A frame that showed a GUI for the first time or left a place of a picture that is still loading empty is incomplete, so the splash screen stays until the next frame.
void UiPlugin::endFrame(core::Engine& engine, const core::Plugin::StageContext&) {
    if (std::exchange(currentDrawn, false)) {
        publishAccessibility(engine);
    }

    if (host->hasAppeared() || images->isWaiting()) {
        engine.getFrames().markIncomplete();
    }
}

// The tree goes to the platform in framebuffer pixels, which screen readers outline on the screen, and the offsets of the areas that scroll take the same scale without the move of the origin.
void UiPlugin::publishAccessibility(core::Engine& engine) {
    ui::AccessibilityTree& tree = context->getAccessibility();
    if (!tree.isEnabled()) {
        return;
    }

    tree.endFrame(focus.getFocusedTarget());
    const graphics::Viewport& viewport = engine.getService<graphics::Viewport>();
    const math::Vec2 origin = viewport.toFramebuffer(backend->toDesign({}));
    for (platform::AccessibilityElement& element : tree.getElements()) {
        element.bounds = toFramebuffer(viewport, element.bounds);
        element.box = toFramebuffer(viewport, element.box);
        element.offset = viewport.toFramebuffer(backend->toDesign(element.offset)) - origin;
    }

    engine.getAccessibility().publish(tree.getElements(), tree.getFocused());
}

math::Rect2D UiPlugin::toFramebuffer(const graphics::Viewport& viewport, const math::Rect2D& rect) const {
    const math::Vec2 min = viewport.toFramebuffer(backend->toDesign(rect.getMin()));
    const math::Vec2 max = viewport.toFramebuffer(backend->toDesign(rect.getMax()));
    return math::Rect2D::fromMinMax(min, max);
}

// The navigation moves on with the real time of the UI, after the events of the GUIs, so a screen that a handler pushes starts its transition in this frame.
void UiPlugin::update(core::Engine& engine, const core::Plugin::StageContext&) {
    unmountEnded();
    deliverEvents();
    if (std::exchange(backRequested, false)) {
        navigation->goBack();
    }

    const ui::PresentationView::Requests requests = presentationView->takeRequests();
    if (const std::shared_ptr<ui::Presentation> tapped = requests.tapped.lock()) {
        static_cast<void>(tapped->dismissByPerson());
    }

    if (const std::shared_ptr<ui::Presentation> released = requests.released.lock()) {
        released->release();
    }

    if (const std::shared_ptr<ui::Presentation> cycled = requests.cycled.lock(); cycled && !cycled->isDismissed()) {
        cycled->setDetent((cycled->getDetent() + 1) % cycled->getOptions().detents.size());
    }

    navigation->update(static_cast<float>(engine.getClock().getUnscaledDelta()));
}

// The screens draw their world in the view of the current scenes alone, so a view that shows other scenes, such as the scenes that a transition leaves, draws none of them again.
void UiPlugin::render(core::Engine&, const core::Plugin::StageContext& stage) {
    if (!stage.view->current) {
        return;
    }

    navigation->render();
}

void UiPlugin::deliverEvents() {
    // Handlers may mount or unmount GUIs, so the loop walks a copy and skips GUIs that are gone.
    delivering.clear();
    for (const ui::GuiHost::Mounted& entry : host->getGuis()) {
        delivering.push_back(entry.gui);
    }

    for (const std::shared_ptr<ui::Gui>& shown : delivering) {
        ui::Gui& gui = *shown;
        const ui::EventQueue& taken = gui.takeEvents();
        for (std::size_t index = 0; index < taken.size() && isMounted(gui); ++index) {
            deliver(gui, taken[index]);
        }
    }

    delivering.clear();
}

void UiPlugin::deliver(ui::Gui& gui, const ui::NodeEvent& event) {
    events.emit(gui, event);
}

// An event delivered at once runs inside whatever changed the GUI, so a failing handler goes to the error screen instead of stopping that change halfway.
void UiPlugin::deliverAtOnce(ui::Gui& gui, const ui::NodeEvent& event) {
    owner->runReporting([&] { deliver(gui, event); });
}

// Every view draws the GUIs of its scenes, a view that leaves through a transition into its own image before the frame ends, and the current view also the GUIs that belong to no scene, which ends the frame. During an effect that shows both scenes, such as a slide, the GUIs of no scene wait for the view of the effect, which draws them on the screen above it, so the bars of an app stay in place while its pages change. The profiler measures the layout and drawing of the GUIs of every view in the scope `ui` under `render`.
void UiPlugin::renderUi(core::Engine& engine, const core::Plugin::StageContext& stage) {
    const debug::ProfileScope scope(engine.getProfiler(), "ui");
    const core::SceneView& view = *stage.view;
    ui::Backend& drawing = getBackend();
    if (view.effect && !view.current) {
        drawing.renderPanes(engine.getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer(), host.get());
        return;
    }
    if (!drawing.isFrameActive()) {
        return;
    }

    if (!drawBegun) {
        drawBegun = true;
        drawing.noticeSafeArea(engine.getService<graphics::Viewport>());
        host->beginDraw();
    }

    if (view.current) {
        drawCurrent(engine, view);
    } else if (!view.scenes.empty()) {
        host->drawLeaving(engine, view);
    }
}

void UiPlugin::drawCurrent(core::Engine& engine, const core::SceneView& view) {
    host->drawCurrent(engine, view, safeAreaVisible);
    currentDrawn = true;

    ui::Backend& drawing = getBackend();
    engine.getService<input::AppTextField>().setTakenOver(drawing.getTextSession().isActive());
    context->applyControls(engine.getService<input::VirtualInput>());

    // The action map of the next frame ignores mouse buttons while the interface owns the pointer, so a click on a button never reaches gameplay, and it leaves the presses the interface answers itself to the interface, such as the cancel that closes a popup. A finger that lands on a touch control from now on belongs to the touch controls.
    engine.getService<input::Input>().setPointerCaptured(isUsingPointer());
    engine.getService<input::Input>().setControlAreas(drawing.getTouchControls());
    engine.getService<input::ActionMaps>().setCapture(getCapture());
}

// A text field that edits takes every key, and a control that listens for a binding takes every key and gamepad button. A control with the focus takes every navigation action and Tab, a play area with the focus leaves the directions, accept and menu to the game, and the UI otherwise takes the presses it answers itself.
input::ActionMap::Capture UiPlugin::getCapture() const {
    using Action = ui::NavigationInput::Action;
    const ImGuiContext& state = *backend->getImGuiContext();
    const ui::GuiLayer::Focused focused = guiLayer->findFocused();
    const bool holding = focused.node != nullptr && focused.node->holdsInput();
    input::ActionMap::Capture capture{.keyboard = holding || state.PlatformImeData.WantTextInput || backend->isEditingText()};
    // A node that holds the input, such as a key capture that listens, hears every gamepad, and the navigation the gamepads that the UI hears.
    if (holding) {
        capture.buttons.set();
        capture.gamepads.set();
    } else {
        for (std::size_t index = 0; index < input::Input::kMaxGamepads; ++index) {
            capture.gamepads.set(index, navigationInput.readsGamepad(index));
        }
    }

    if (focus.getOwner() != ui::FocusNavigator::Owner::None) {
        capture.keys.set(static_cast<std::size_t>(input::Key::Tab));
    }

    for (std::size_t index = 0; index < ui::NavigationInput::kActionCount; ++index) {
        const auto action = static_cast<Action>(index);
        if (answers(action)) {
            addCapture(capture, navigationInput.getBindings(action));
        }
    }

    // The keys that nodes hold, and the keys and actions that the nodes from the focus out name, stay with the UI.
    capture.keys |= guiLayer->getHeldKeys();
    for (const ui::Component* node = focused.node; node != nullptr; node = node->getParent()) {
        for (const input::Key key : node->getCommon().keys) {
            capture.keys.set(static_cast<std::size_t>(key));
        }
        for (const Action action : node->getCommon().actions) {
            addCapture(capture, navigationInput.getBindings(action));
        }
    }

    return capture;
}

// A control with the focus answers every navigation action, and otherwise the focus answers the actions it acts on and the navigation the cancel that goes back.
bool UiPlugin::answers(ui::NavigationInput::Action action) const {
    using Action = ui::NavigationInput::Action;
    const bool control = focus.getOwner() == ui::FocusNavigator::Owner::Control;
    switch (action) {
    case Action::Accept:
        return focus.answersAccept();
    case Action::Cancel:
        return focus.answersCancel() || navigation->canGoBack();
    case Action::Focus:
        return focus.answersFocus();
    case Action::Left:
    case Action::Right:
    case Action::Up:
    case Action::Down:
    case Action::Menu:
    case Action::PagePrevious:
    case Action::PageNext:
    case Action::First:
    case Action::Last:
        return control;
    }

    return false;
}

void UiPlugin::addCapture(input::ActionMap::Capture& capture, const std::vector<input::ActionMap::Binding>& bindings) {
    for (const input::ActionMap::Binding& binding : bindings) {
        switch (binding.source) {
        case input::ActionMap::Binding::Source::Key:
            capture.keys.set(static_cast<std::size_t>(binding.key));
            break;
        case input::ActionMap::Binding::Source::GamepadButton:
            capture.buttons.set(static_cast<std::size_t>(binding.gamepadButton));
            break;
        case input::ActionMap::Binding::Source::GamepadAxis:
            capture.axes.set(static_cast<std::size_t>(binding.gamepadAxis));
            break;
        case input::ActionMap::Binding::Source::GamepadStick:
            capture.axes.set(static_cast<std::size_t>(binding.rightStick ? input::GamepadAxis::RightX : input::GamepadAxis::LeftX));
            capture.axes.set(static_cast<std::size_t>(binding.rightStick ? input::GamepadAxis::RightY : input::GamepadAxis::LeftY));
            break;
        default:
            break;
        }
    }
}

std::shared_ptr<ui::Gui> UiPlugin::createGui(const core::Json& tree, ui::Placement placement) const {
    return std::make_shared<ui::Gui>(getComponents(), tree, placement);
}

void UiPlugin::mount(std::shared_ptr<ui::Gui> gui, int layer, const std::shared_ptr<const core::Scene>& scene, core::Lifetime lifetime) {
    if (gui && gui->getPlacement() == ui::Placement::Region) {
        throw std::invalid_argument("Only the navigation mounts a GUI of the region placement, as the GUI of a screen.");
    }

    checkMountable(gui);
    context->getHandover().give(*context, *gui);
    host->add({.gui = gui, .lifetime = std::move(lifetime), .scene = scene, .scened = scene != nullptr, .layer = layer});
    attach(gui);
}

// Unmounting runs listeners that may mount and unmount GUIs, so the GUIs that leave are taken first, into storage that the next update reuses.
void UiPlugin::unmountEnded() {
    for (const ui::GuiHost::Mounted& entry : host->getGuis()) {
        if (entry.lifetime.isEnded()) {
            ended.push_back(entry.gui);
        }
    }

    for (const std::shared_ptr<ui::Gui>& gui : ended) {
        unmount(*gui);
    }

    ended.clear();
}

// The GUI of a screen of a stack belongs to the scene of the GUI of its area and draws right after that GUI, and the GUI of a presentation belongs to no scene and draws above every other GUI.
void UiPlugin::mountScreen(const ui::Screen& screen, const ui::Region* region) {
    const std::shared_ptr<ui::Gui> gui = screen.getGui();
    checkMountable(gui);
    if (region == nullptr) {
        host->add({.gui = gui, .screen = &screen});
        attach(gui);
        return;
    }

    const ui::GuiHost::Mounted& found = host->findRegionHost(*region);
    host->add({.gui = gui, .scene = found.scene, .scened = found.scened, .screen = &screen, .host = region->gui, .hostNode = region->node, .drawLayer = found.drawLayer, .drawOrder = found.drawOrder});
    attach(gui);
}

void UiPlugin::moveScreen(const ui::Gui& gui, const ui::Region& region) {
    host->moveScreen(gui, region);
}

void UiPlugin::checkMountable(const std::shared_ptr<ui::Gui>& gui) const {
    if (owner == nullptr) {
        throw std::logic_error("The UI plugin has not started.");
    }

    if (!gui || host->isMounted(*gui)) {
        throw std::invalid_argument("Only a GUI that is not mounted can be mounted.");
    }
}

// A GUI that comes or goes changes the screen, so an app that redraws on change draws the next frame.
void UiPlugin::attach(const std::shared_ptr<ui::Gui>& gui) {
    gui->attach([this](ui::Gui& target, const ui::NodeEvent& event) { deliverAtOnce(target, event); });
    owner->requestRedraw();
    owner->getEvents().emit(GuiMounted{.gui = gui});
}

// GUIs are only mounted while the plugin runs, so a GUI that is found has an engine to report to.
bool UiPlugin::unmount(const ui::Gui& gui) {
    const std::shared_ptr<ui::Gui> unmounted = host ? host->remove(gui) : nullptr;
    if (!unmounted) {
        return false;
    }

    focus.forget(*unmounted);
    const ui::EventQueue unmounts = unmounted->detach();
    for (std::size_t index = 0; index < unmounts.size(); ++index) {
        deliverAtOnce(*unmounted, unmounts[index]);
    }

    owner->requestRedraw();
    owner->getEvents().emit(GuiUnmounted{.gui = unmounted});
    guiUnmounted.emit(gui);
    if (navigation) {
        navigation->closeHostedBy(*unmounted);
    }

    return true;
}

void UiPlugin::checkRegion(const ui::Region& region) const {
    static_cast<void>(host->findRegionHost(region));
}

bool UiPlugin::isMounted(const ui::Gui& gui) const {
    return host && host->isMounted(gui);
}

std::shared_ptr<ui::Gui> UiPlugin::findMounted(const ui::Gui* gui) const {
    return host ? host->findMounted(gui) : nullptr;
}

bool UiPlugin::isComplete(const ui::Gui& gui) const {
    return host->isComplete(gui);
}

ui::StyleKey UiPlugin::getSystemConditions(core::Engine& engine) {
    using Condition = ui::StyleKey::Condition;
    const platform::System& system = engine.getSystem();
    const platform::AccessibilitySettings& settings = engine.getAccessibility().getSettings();
    ui::StyleKey conditions = ui::StyleKey::of(system.getTheme() == platform::Theme::Dark ? Condition::Dark : Condition::Light);

    if (settings.highContrast) {
        conditions |= ui::StyleKey::of(Condition::HighContrast);
    }

    if (settings.reducedMotion) {
        conditions |= ui::StyleKey::of(Condition::ReducedMotion);
    }

    if (settings.reducedTransparency) {
        conditions |= ui::StyleKey::of(Condition::ReducedTransparency);
    }

    if (settings.screenReader) {
        conditions |= ui::StyleKey::of(Condition::ScreenReader);
    }

    return conditions | getPlatformConditions(system.getInfo());
}

ui::StyleKey UiPlugin::getPlatformConditions(const platform::SystemInfo& info) {
    using Condition = ui::StyleKey::Condition;
    using Kind = platform::SystemInfo::DeviceKind;

    // A desktop and a browser point with a mouse or a trackpad that hovers, a phone and a tablet with a finger, and a TV moves the focus with its remote.
    ui::StyleKey conditions;
    if (info.deviceKind == Kind::Desktop || info.deviceKind == Kind::Browser) {
        conditions = ui::StyleKey::of(Condition::FinePointer) | ui::StyleKey::of(Condition::HoverCapable);
    } else if (info.deviceKind == Kind::Phone || info.deviceKind == Kind::Tablet) {
        conditions = ui::StyleKey::of(Condition::CoarsePointer);
    }

    switch (info.os) {
    case platform::SystemInfo::Os::MacOs:
        return conditions | ui::StyleKey::of(Condition::Macos);
    case platform::SystemInfo::Os::Windows:
        return conditions | ui::StyleKey::of(Condition::Windows);
    case platform::SystemInfo::Os::Linux:
        return conditions | ui::StyleKey::of(Condition::Linux);
    case platform::SystemInfo::Os::Ios:
        return conditions | ui::StyleKey::of(Condition::Ios);
    case platform::SystemInfo::Os::IpadOs:
        return conditions | ui::StyleKey::of(Condition::Ipados);
    case platform::SystemInfo::Os::TvOs:
        return conditions | ui::StyleKey::of(Condition::Tvos);
    case platform::SystemInfo::Os::Android:
        return conditions | ui::StyleKey::of(info.deviceKind == Kind::Tv ? Condition::AndroidTv : Condition::Android);
    case platform::SystemInfo::Os::Web:
        return conditions | ui::StyleKey::of(Condition::Web);
    case platform::SystemInfo::Os::Port:
        return conditions;
    }

    return conditions;
}

void UiPlugin::checkComponentStyles(const ui::Theme& theme) const {
    for (const auto& [kind, styles] : theme.getComponentStyles()) {
        const ui::KindDescriptor* descriptor = components->findKind(kind);
        if (descriptor == nullptr) {
            throw std::invalid_argument("The theme \"" + theme.getName() + "\" styles the component \"" + kind + "\", which the UI does not know.");
        }

        const std::string path = "theme.components." + kind;
        if (styles.style) {
            styles.style->requireParts(*descriptor, path);
        }

        for (const auto& [variant, style] : styles.variants) {
            style->requireParts(*descriptor, path + ".variants." + variant);
        }
    }
}

void UiPlugin::addTheme(ui::Theme theme) {
    if (theme.getName() == ui::Theme::kDebugName) {
        throw std::invalid_argument("The theme name \"debug\" belongs to the windows of the debug tools. Give the theme another name.");
    }

    if (components) {
        checkComponentStyles(theme);
    }

    const std::string name = theme.getName();
    const auto existing = themes.find(name);
    const std::optional<ui::Theme::Changes> replaced = existing != themes.end() && backend ? std::optional(ui::Theme::compare(existing->second, theme)) : std::nullopt;
    const auto added = themes.insert_or_assign(name, std::move(theme)).first;
    if (sounds) {
        sounds->load(added->second);
    }

    if (backend && (name == themeName || name == themes.find(themeName)->second.getHighContrast())) {
        setTheme(themeName);
        return;
    }

    // The nodes that draw a subtree with a registered theme of their own follow it when it is added again, such as from its file.
    if (replaced && components) {
        context->changeTheme(*replaced, *components);
    }
}

void UiPlugin::setTheme(std::string_view name, const ThemeTransition& transition) {
    const auto found = themes.find(name);
    if (found == themes.end()) {
        throw std::invalid_argument("The UI has no theme named \"" + std::string(name) + "\".");
    }

    const std::string& variant = found->second.getHighContrast();
    if (!variant.empty() && !themes.contains(variant)) {
        throw std::invalid_argument("The theme \"" + std::string(name) + "\" names the high contrast theme \"" + variant + "\", which the UI does not know.");
    }

    themeName = found->first;
    const platform::AccessibilitySettings settings{.highContrast = shownHighContrast, .reducedTransparency = shownOpaque, .forcedColors = shownForcedColors};
    applyTheme(settings, transition);
}

void UiPlugin::noticeLayoutSources() {
    std::uint64_t sources = images->getRevision() + images->getArrivals() + libraryRevision.value_or(0);
    for (const auto& [name, shown] : shownFamilies) {
        sources += shown.revision;
    }

    if (images->isWaiting() || sources != layoutSources) {
        layoutSources = sources;
        context->changeLayoutEnvironment();
    }
}

void UiPlugin::applyTheme(const platform::AccessibilitySettings& settings, const ThemeTransition& transition) {
    shownHighContrast = settings.highContrast;
    shownOpaque = settings.reducedTransparency;
    shownForcedColors = settings.forcedColors;
    ui::Theme next = buildShownTheme();
    ui::Theme::Changes changes = ui::Theme::compare(shownTheme, next);
    if (!backend) {
        shownTheme = std::move(next);
        return;
    }

    // A transition starts from the theme on screen, which may be the middle of another transition, and shows its first step at once, as a switch without one shows the new theme at once, so a GUI that the same update mounts for the new theme draws in it.
    if (transition.duration > 0.0F && !motionReduced && !changes.isEmpty()) {
        themeMotion = ThemeMotion{.from = shownTheme, .to = std::move(next), .changes = std::move(changes), .transition = transition};
        advanceThemeMotion(0.0F);
        return;
    }

    themeMotion.reset();
    shownTheme = std::move(next);
    showTheme(changes);
}

ui::Theme UiPlugin::buildShownTheme() const {
    const ui::Theme& chosen = themes.find(themeName)->second;
    const auto variant = shownHighContrast && !chosen.getHighContrast().empty() ? themes.find(chosen.getHighContrast()) : themes.end();
    ui::Theme built = variant != themes.end() ? variant->second : chosen;

    // Higher contrast changes how the UI looks and never how it sounds, so the high contrast theme plays the sounds of the chosen theme.
    for (std::size_t index = 0; index < ui::Theme::kSoundCount; ++index) {
        const auto role = static_cast<ui::Theme::Sound>(index);
        const ui::Theme::Cue* cue = chosen.getSound(role);
        built.setSound(role, cue != nullptr ? std::optional<ui::Theme::Cue>(*cue) : std::nullopt);
    }

    if (shownOpaque) {
        built.makeSurfacesOpaque();
    }

    if (shownForcedColors) {
        built.applyForcedColors(*shownForcedColors);
    }

    return built;
}

void UiPlugin::showTheme(const ui::Theme::Changes& changes) {
    const ui::Theme& theme = shownTheme;
    for (std::size_t index = 0; index < ui::Theme::kFontCount; ++index) {
        (void)backend->getFont(theme.getFont(static_cast<ui::Theme::Font>(index)).font);
    }

    backend->makeCurrent();
    styledPoints = backend->getPointsPerUnit();
    theme.applyTo(ImGui::GetStyle(), styledPoints);

    // The windows of ImGui draw in the body font at the size of its em square, which ImGui measures from the ascent to the descent of the face.
    const ui::Theme::FontStyle& body = theme.getFont(ui::Theme::Font::Body);
    ImGui::GetIO().FontDefault = backend->getFont(body.font);
    ImGui::GetStyle().FontSizeBase = backend->getFontHeight(body.font, body.size);
    context->setTheme(theme);
    if (components) {
        context->changeTheme(changes, *components);
    }
}

// Each frame of a transition shows the theme between its two ends at the eased share of its time, and repaints the kinds that read a value that moves. The values that cannot move switch once the share passes the middle, and the last frame shows the new theme exactly.
void UiPlugin::advanceThemeMotion(float delta) {
    if (!themeMotion) {
        return;
    }

    ThemeMotion& motion = *themeMotion;
    motion.elapsed = std::min(motion.elapsed + delta, motion.transition.duration);
    const float progress = motion.elapsed / motion.transition.duration;
    const ui::Theme::Bezier& easing = motion.transition.easing;
    const float share = math::Easing::cubicBezier(progress, easing.x1, easing.y1, easing.x2, easing.y2);
    const bool crossing = !motion.halfPassed && share >= 0.5F;
    motion.halfPassed = motion.halfPassed || crossing;
    if (progress >= 1.0F) {
        const ui::Theme::Changes changes = crossing ? std::move(motion.changes) : ui::Theme::Changes{.tokens = motion.changes.tokens};
        shownTheme = std::move(motion.to);
        themeMotion.reset();
        showTheme(changes);
        return;
    }

    shownTheme = ui::Theme::lerp(motion.from, motion.to, share);
    showTheme(crossing ? motion.changes : ui::Theme::Changes{.tokens = motion.changes.tokens});
    context->requestFrame();
}

const ui::Theme* UiPlugin::findTheme(std::string_view name) const {
    const auto found = themes.find(name);
    return found != themes.end() ? &found->second : nullptr;
}

std::vector<std::string> UiPlugin::getThemes() const {
    std::vector<std::string> names;
    for (const auto& [name, theme] : themes) {
        names.push_back(name);
    }

    return names;
}

std::string UiPlugin::addTheme(core::Engine& engine, const core::JsonReader& definition, std::string_view base) {
    const auto baseTheme = themes.find(base);
    if (baseTheme == themes.end()) {
        throw std::invalid_argument("The UI has no theme named \"" + std::string(base) + "\" to start from.");
    }

    // clang-format off
    ui::Theme theme = ui::Theme::fromJson(definition, baseTheme->second, [&engine](std::string_view texture, graphics::Texture::Options options) {
        return engine.getAssets().load<graphics::Texture>("texture", texture, graphics::TextureAssetOptions::write(options));
    });
    // clang-format on
    text::FontLibrary& library = engine.getService<text::FontLibrary>();
    for (const auto& [name, file] : theme.getFontFiles()) {
        if (!library.findFamily(name)) {
            const text::FontFamily::Faces faces{.regular = engine.getAssets().load<std::shared_ptr<text::Font>>("font", file), .systemFonts = library.getSystemFonts()};
            (void)library.addFamily(name, std::make_shared<text::FontFamily>(faces), getLifetime());
        }
    }

    // ImGui draws a role with the TrueType faces of its family, so a role names a family whose regular face is a TrueType font.
    syncFonts(engine);
    for (std::size_t index = 0; index < ui::Theme::kFontCount; ++index) {
        const std::string& font = theme.getFont(static_cast<ui::Theme::Font>(index)).font;
        if (!library.findFamily(font) || !getBackend().hasFont(font)) {
            throw std::invalid_argument("The theme \"" + theme.getName() + "\" uses the font \"" + font + "\", which is neither a TrueType family of \"graphics.addFontFamily\" nor listed in \"fontFiles\".");
        }
    }

    for (std::size_t index = 0; index < ui::Theme::kSoundCount; ++index) {
        const ui::Theme::Cue* cue = theme.getSound(static_cast<ui::Theme::Sound>(index));
        if (cue != nullptr && !engine.getAssets().exists(cue->sound)) {
            throw std::invalid_argument("The theme \"" + theme.getName() + "\" plays the sound file \"" + cue->sound + "\", which the package does not hold.");
        }
    }

    std::string name = theme.getName();
    addTheme(std::move(theme));
    return name;
}

std::string UiPlugin::loadTheme(core::Engine& engine, std::string_view path, std::string_view base) {
    const std::shared_ptr<const core::Json> document = engine.getAssets().load<std::shared_ptr<const core::Json>>("json", path);
    std::string name = addTheme(engine, core::JsonReader(*document, path), base);
    themeFiles.insert_or_assign(io::Path::normalize(path), std::string(base));
    return name;
}

// An editor may still be writing a file when it is seen, so a theme that fails to build waits for the next save.
// The code that a hot reload runs next may mount the GUIs again, so the GUIs that show now keep what the person did to them for the GUIs that take their place.
void UiPlugin::reloadChangedFiles(core::Engine& engine, std::span<const std::string> paths) {
    for (const ui::GuiHost::Mounted& entry : host->getGuis()) {
        if (entry.screen == nullptr) {
            context->getHandover().keep(*entry.gui);
        }
    }

    for (const std::string& path : paths) {
        if (!io::Path::isInside(path, io::Path::kContentDirectory)) {
            continue;
        }

        const std::string_view asset = std::string_view(path).substr(io::Path::kContentDirectory.size() + 1);
        sounds->reload(asset);

        const auto theme = themeFiles.find(asset);
        if (theme == themeFiles.end() || !engine.getPackage().exists(path)) {
            continue;
        }

        try {
            const std::shared_ptr<const core::Json> document = engine.getAssets().load<std::shared_ptr<const core::Json>>("json", theme->first);
            const std::string name = addTheme(engine, core::JsonReader(*document, theme->first), theme->second);
            core::Log::info("Reloaded the theme \"{}\" from \"{}\".", name, theme->first);
        } catch (const std::exception& error) {
            core::Log::warning("The theme \"{}\" could not be reloaded yet: {}", theme->first, error.what());
        }
    }
}

std::vector<std::uint8_t> UiPlugin::getTrueTypeData(const std::shared_ptr<text::Font>& face) {
    const auto* font = dynamic_cast<const text::TrueTypeFont*>(face.get());
    return font != nullptr ? std::vector<std::uint8_t>(font->getData().begin(), font->getData().end()) : std::vector<std::uint8_t>();
}

// The library lists its names only when one starts or stops answering, so a frame that changes no family reads only the revisions of the families it shows. A family that hot reload read again or a name that another family took hands ImGui its new files.
void UiPlugin::syncFonts(core::Engine& engine) {
    text::FontLibrary& library = engine.getService<text::FontLibrary>();
    if (library.getRevision() != libraryRevision) {
        libraryRevision = library.getRevision();
        for (const std::string& name : library.getFamilyNames()) {
            const std::shared_ptr<text::FontFamily> family = library.findFamily(name);
            const auto [shown, added] = shownFamilies.try_emplace(name);
            if (!added && shown->second.family.lock() == family) {
                continue;
            }

            shown->second = ShownFamily{.family = family, .revision = family->getRevision()};
            ui::Backend::FontFiles files = readFamilyFiles(*family);
            if (files.regular.empty()) {
                continue;
            }

            if (getBackend().hasFont(name)) {
                changedFonts.emplace_back(name, std::move(files));
            } else {
                getBackend().addFont(name, std::move(files));
            }
        }
    }

    for (auto& [name, shown] : shownFamilies) {
        const std::shared_ptr<text::FontFamily> family = shown.family.lock();
        if (!family || family->getRevision() == shown.revision) {
            continue;
        }

        shown.revision = family->getRevision();
        if (ui::Backend::FontFiles files = readFamilyFiles(*family); !files.regular.empty()) {
            changedFonts.emplace_back(name, std::move(files));
        }
    }
}

ui::Backend::FontFiles UiPlugin::readFamilyFiles(const text::FontFamily& family) {
    const text::FontFamily::Faces& faces = family.getFaces();
    ui::Backend::FontFiles files{.regular = getTrueTypeData(faces.regular), .bold = getTrueTypeData(faces.bold), .italic = getTrueTypeData(faces.italic), .boldItalic = getTrueTypeData(faces.boldItalic)};
    if (files.regular.empty()) {
        return files;
    }

    for (const std::shared_ptr<text::Font>& fallback : faces.fallbacks) {
        if (std::vector<std::uint8_t> data = getTrueTypeData(fallback); !data.empty()) {
            files.fallbacks.push_back(std::move(data));
        }
    }

    return files;
}

// A file that is still being written keeps the font as it was until the next save.
void UiPlugin::replaceChangedFonts() {
    if (changedFonts.empty()) {
        return;
    }

    for (auto& [name, files] : std::exchange(changedFonts, {})) {
        try {
            backend->replaceFont(name, std::move(files));
            context->changeLayoutEnvironment();
            core::Log::info("Reloaded the UI font \"{}\".", name);
        } catch (const std::exception& error) {
            core::Log::warning("The UI font \"{}\" could not be reloaded yet: {}", name, error.what());
        }
    }

    showTheme({});
}

// Back closes the overlay on top or a dialog, which the UI does itself, and goes back in the navigation of the app while it can.
bool UiPlugin::isTakingBack() const {
    return !focus.getOverlays().isEmpty() || navigation->canGoBack();
}

void UiPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (isMoving()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

// A GUI lays out as it draws for the first time, so the code of the app that places the world around its nodes finds their bounds only from the next frame. A picture that is still loading leaves its place empty.
bool UiPlugin::isMoving() const {
    if (!backend) {
        return false;
    }

    if (context->isFrameRequested() || backRequested || navigation->isAnimating() || presentationView->hasRequests() || layers.isAnimating() || router.hasQueued()) {
        return true;
    }

    return std::ranges::any_of(host->getGuis(), [](const ui::GuiHost::Mounted& entry) { return entry.gui->hasEvents(); });
}

bool UiPlugin::isUsingPointer() const {
    if (backend == nullptr) {
        return false;
    }

    const std::optional<std::uint64_t> finger = owner->getService<input::PointerEmulation>().getMouseFinger();
    return finger ? router.isUsingPointer(*finger) : router.isUsingPointer();
}

bool UiPlugin::isUsingPointer(std::uint64_t touchId) const {
    return backend != nullptr && router.isUsingPointer(touchId);
}

bool UiPlugin::isUsingKeyboard() const {
    return backend != nullptr && router.isUsingKeyboard();
}

} // namespace haylen::ui
