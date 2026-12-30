#include "haylen/ui/Ui.hpp"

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

#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/SceneView.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/debug/ProfileScope.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureAssetOptions.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/ActionMap.hpp"
#include "haylen/input/ActionMaps.hpp"
#include "haylen/input/AppTextField.hpp"
#include "haylen/input/GestureRecognizer.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/input/PointerEmulation.hpp"
#include "haylen/input/VirtualInput.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/localization/CatalogsClient.hpp"
#include "haylen/math/Easing.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "haylen/platform/EmbeddedRuntime.hpp"
#include "haylen/platform/EmbeddedRuntimesPlugin.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Output.hpp"
#include "haylen/platform/Outputs.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/platform/TextCurve.hpp"
#include "haylen/platform/Theme.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/TextPlugin.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/GuiAnchor.hpp"
#include "haylen/ui/ImageLibrary.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/KindEvent.hpp"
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
#include "ui/AccessibilityActions.hpp"
#include "ui/DerivedThemes.hpp"
#include "ui/EdgeBackView.hpp"
#include "ui/GuiHost.hpp"
#include "ui/MessageView.hpp"
#include "ui/PixelReads.hpp"
#include "ui/PresentationView.hpp"
#include "ui/SoundLibrary.hpp"
#include "ui/SurfaceRunner.hpp"
#include "ui/ThemeFiles.hpp"
#include "ui/ThemeFonts.hpp"
#include "ui/VideoLibrary.hpp"
#include "ui/components/BuiltInComponents.hpp"
#include "ui/editing/TextEditMenuView.hpp"
#include "ui/editing/TextHandlesView.hpp"
#include "ui/editing/TextSession.hpp"
#include "ui/input/FileDrag.hpp"
#include "ui/layers/DebugLayer.hpp"
#include "ui/native/NativeViewCompositor.hpp"

namespace haylen::ui {

Ui::Ui() : derivedThemes(std::make_unique<ui::DerivedThemes>()), themeFiles(std::make_unique<ui::ThemeFiles>()), themeFonts(std::make_unique<ui::ThemeFonts>()) {
    for (ui::Theme theme : {ui::Theme::dark(), ui::Theme::light(), ui::Theme::darkHighContrast(), ui::Theme::lightHighContrast(), ui::Theme::debug()}) {
        const auto added = std::make_shared<const ui::Theme>(std::move(theme));
        themes.add(added->getName(), added, engineThemes.getLifetime());
        answeredThemes.emplace(added->getName(), added);
    }
}

Ui::~Ui() = default;

ui::ComponentRegistry& Ui::getComponents() const {
    if (!components) {
        throw std::logic_error("The kinds of UI nodes exist once the UI plugin started.");
    }

    return *components;
}

void Ui::start(core::Engine& engine, core::Lifetime value, platform::NativeViewsClient nativeViewsClient, localization::FormatterClient formatter) {
    pluginLifetime = std::move(value);
    engine.getTypes().add<GuiMounted>();
    engine.getTypes().add<GuiUnmounted>();
    engine.getTypes().add<ui::Edges>();
    engine.getTypes().add<ui::Corners>();
    engine.getTypes().add<ui::BorderSide>();
    engine.getTypes().add<ui::Shadow>();
    engine.getTypes().add<ui::BoxStyle>();
    engine.getTypes().add<ui::TextStyle>();
    engine.getTypes().add<ui::Effects>();
    components = std::make_unique<ui::ComponentRegistry>(engine.getTypes(), engine.getAssets());
    ui::BuiltInComponents::addAll(*components);
    owner = &engine;

    // The backend hears input only through the layer of the GUIs, at the order of the GUIs of the app, and the debug tools draw on top of every layer.
    backend = std::make_unique<ui::Backend>(panes, engine.getWindow(), engine.getSystem());
    backend->setInputClock([&engine] { return engine.getInputTime(); });
    guiLayer = std::make_shared<ui::GuiLayer>(*backend, focus);
    guiLayer->setActionAnswer([this](ui::NavigationInput::Action action) { return answers(action); });
    guiLayer->setPlayAreasOpen(true);
    fileDrag = std::make_unique<ui::FileDrag>();
    debugLayer = std::make_shared<ui::DebugLayer>(*guiLayer, *backend);
    guiLayer->setFront(debugLayer.get());
    layers.add(guiLayer);
    layers.add(debugLayer);
    router.setMapping(&engine.getService<graphics::Viewport>(), backend->getOrigin(), backend->getScale());

    // The UI follows the focus of the window and the on-screen keyboard before the listeners of the app hear of them.
    core::EventBus& bus = engine.getEvents();
    const core::EventBus::Options first{.priority = core::EventBus::kBeforeApp};
    listeners.add(bus.on<core::Engine::WindowFocusGained>([this](const core::Engine::WindowFocusGained&, core::EventBus::Event&) { backend->setFocused(true); }, first));
    // clang-format off
    const auto loseFocus = [this](const core::Engine::WindowFocusLost&, core::EventBus::Event&) {
        router.queueCancel(ui::InputRouter::Presses::All);
        backend->setFocused(false);
    };
    // clang-format on
    listeners.add(bus.on<core::Engine::WindowFocusLost>(loseFocus, first));

    // A screen that turns upside down keeps its size, so the orientation tells it, while the size alone tells a turn that the orientation reports only later.
    const math::Vec2 windowSize = engine.getWindow().getFramebufferSize();
    landscape = windowSize.x > windowSize.y;
    listeners.add(bus.on<core::Engine::WindowResized>([this](const core::Engine::WindowResized& resized, core::EventBus::Event&) { followTurn({resized.width, resized.height}); }, first));
    listeners.add(bus.on<core::Engine::WindowOrientationChanged>([this](const core::Engine::WindowOrientationChanged&, core::EventBus::Event&) { router.queueCancel(ui::InputRouter::Presses::OnScreen); }, first));
    engine.getGraphics().follow({.released = [this](gpu::Device&) { backend->loseInput(); }}, pluginLifetime);
    listeners.add(bus.on<core::Engine::KeyboardShown>([this](const core::Engine::KeyboardShown& keyboard, core::EventBus::Event&) { backend->setKeyboardArea({keyboard.x, keyboard.y, keyboard.width, keyboard.height}); }, first));
    listeners.add(bus.on<core::Engine::KeyboardHidden>([this](const core::Engine::KeyboardHidden&, core::EventBus::Event&) { backend->setKeyboardArea({}); }, first));
    listeners.add(bus.on<core::Engine::PackageChanged>([this](const core::Engine::PackageChanged& changed, core::EventBus::Event&) { reloadChangedFiles(changed.paths); }, first));

    // The app lets go of its screens as the warning reaches it, and the UI then of the pictures that they showed.
    listeners.add(bus.on<core::Engine::AppLowMemory>([this](const core::Engine::AppLowMemory&, core::EventBus::Event&) { images->releaseUnshown(); }, {.priority = core::EventBus::kAfterApp}));
    listeners.add(bus.on<core::Engine::NetworkOnline>([this](const core::Engine::NetworkOnline&, core::EventBus::Event&) { images->retryFailures(); }, first));

    // The UI takes the back before the app hears it, while a popup is open or the navigation can go back.
    // clang-format off
    listeners.add(bus.on<core::Engine::BackRequested>([this](const core::Engine::BackRequested&, core::EventBus::Event& event) {
        if (isTakingBack()) {
            event.consume();
        }
    }, first));
    // clang-format on

    // The files that the person drags from the system belong to the innermost node under them that takes files, and to the app where none does.
    // clang-format off
    listeners.add(bus.on<core::Engine::FilesDragged>([this](const core::Engine::FilesDragged& dragged, core::EventBus::Event&) {
        const math::Vec2 point{dragged.x, dragged.y};
        if (dragged.over) {
            fileDrag->move(guiLayer->findFileTarget(backend->toUi(point)), point);
        } else {
            fileDrag->leave();
        }
    }, first));
    listeners.add(bus.on<core::Engine::FilesDropped>([this](const core::Engine::FilesDropped& dropped, core::EventBus::Event& event) {
        const math::Vec2 point{dropped.x, dropped.y};
        if (fileDrag->drop(guiLayer->findFileTarget(backend->toUi(point)), dropped.files, point)) {
            event.consume();
        }
    }, first));
    // clang-format on

    // The UI hears the input of the player in the order of the plugins, before the scenes, and the router hands it to the layers in the stage of the input, while the pointer over an output reaches the surface that the output shows.
    listeners.add(engine.getService<input::Input>().on([this](const platform::Event& input) { event(input); }, pluginLifetime));
    listeners.add(bus.on<platform::Outputs::OutputInput>([this](const platform::Outputs::OutputInput& received, core::EventBus::Event&) { receiveOutputInput(*received.input); }, first));

    safeAreaVisible = engine.getConfig().debug.showSafeArea;
    scaling = engine.getConfig().uiScaling;
    // clang-format off
    images = std::make_unique<ui::ImageLibrary>(engine.getAssets(), engine.getGraphics(), engine.getJobs());
    sounds = std::make_unique<ui::SoundLibrary>(engine.getAssets(), engine.findClient<haylen::audio::MixerClient>(), engine.getJobs());
    pixelReads = std::make_unique<ui::PixelReads>();
    videos = std::make_unique<ui::VideoLibrary>(engine);
    text::FontLibrary& library = engine.getService<text::FontLibrary>();
    contextSources = ui::Context::Sources{
        .images = [this](std::string_view path, float scale) { return images->getTexture(path, getImageFilter(), scale); },
        .imageSizes = [this](std::string_view path) { return images->getSize(path, getImageFilter()); },
        .imageFailures = [this](std::string_view path) { return images->findFailure(path, getImageFilter()); },
        .fonts = [&library](std::string_view name) { return library.findFamily(name); },
        .drawLists = [&engine](HaylenHandle list) { return getDrawList(engine, list); },
        .languages = [this](std::string_view language) { return languageProviders.find(language); },
        .themes = [this](std::string_view name) { return findTheme(name); },
        .textures = [this](std::string_view path, graphics::Texture::Options options) { return images->isVector(path) ? std::nullopt : std::optional(images->getTexture(path, options.filter.value_or(owner->getGraphics().getDefaultFilter()), 1.0F)); },
        .sounds = [this](ui::Theme::Sound role, const ui::Theme::Cue& cue) { sounds->play(role, cue, elapsed); },
        .soundFiles = [this](std::string_view path) { sounds->load(path); },
        .pixels = [this](std::string_view path, int x, int y, ui::Context::PixelRead done, core::Lifetime lifetime) { readPixel(path, x, y, std::move(done), std::move(lifetime)); },
        .soundViews = [this](std::string_view path) -> const ui::Context::SoundFile& { return sounds->findView(path); },
        .voices = [this](const haylen::audio::Sound& sound, const haylen::audio::MixerClient::PlayOptions& options, core::Lifetime lifetime) { return sounds->playView(sound, options, lifetime); },
        .mixer = [this] { return sounds->getMixer(); },
        .videos = [this](std::string_view path, const graphics::Video::Options& options, core::Lifetime lifetime) { return videos->open(path, options, lifetime); },
        .closedVideos = [this](const graphics::Video& video) { videos->close(video); },
        .runtimes = [&engine](std::uint64_t id) { return findRuntime(engine, id); },
        .formatter = formatter,
    };
    context = std::make_unique<ui::Context>(*backend, focus, drag, items, inspector, engine.findClient<localization::CatalogsClient>(), engine.getService<input::Input>(), engine.getJobs(), contextSources, engine.getService<haylen::text::TextPlugin>().getRegistry());
    // clang-format on
    nativeViewsService = nativeViewsClient;
    nativeViews = std::make_unique<ui::NativeViewCompositor>(engine, nativeViewsClient, ui::NativeViewCompositor::Destination{}, nativeViewNumbers);
    context->setNativeViews(nativeViews.get());

    for (const auto& [name, theme] : answeredThemes) {
        sounds->load(*theme);
    }

    setTheme(themeName);
    navigation = std::make_unique<ui::Navigation>(engine, *this);
    presentationView = std::make_unique<ui::PresentationView>(*backend, *context, *guiLayer);
    edgeBackView = std::make_unique<ui::EdgeBackView>(*backend, *context, *guiLayer, *navigation);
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
        .edgeBackView = *edgeBackView,
        .textHandlesView = *textHandlesView,
        .textEditMenuView = *textEditMenuView,
        .messageView = *messageView,
        .layers = layers,
        .accessibilityProviders = accessibilityProviders,
        .guiLayer = *guiLayer,
        .debugLayer = *debugLayer,
    });
    // A press that comes before the person saw where the one before it led goes nowhere, neither to another screen nor to the app.
    // clang-format off
    focus.setBackHandler([this] {
        if (navigation->isShowingBack()) {
            return true;
        }

        if (!navigation->canGoBack()) {
            return false;
        }

        backRequested = true;
        return true;
    });
    // clang-format on
    focus.setFrameFinder([this](const ui::Gui& gui) { return host->findFrame(gui); });
}

void Ui::stop(core::Engine& engine) {
    listeners.clear();
    focusedSurface = nullptr;
    if (context) {
        context->releaseControls(engine.getService<input::VirtualInput>());
    }

    engine.getService<input::Input>().setPointerCaptured(false);
    engine.getService<input::Input>().setScrollCaptured(false);
    engine.getService<input::Input>().setControlAreas({});
    engine.getService<input::ActionMaps>().setCapture({});

    // No GUI is left to report events, and listeners holding functions of scripts let go before their runtime closes.
    if (navigation) {
        navigation->closeAll();
        navigation.reset();
    }

    focus.setBackHandler({});
    focus.setFrameFinder({});
    backRequested = false;
    edgeBackView.reset();
    presentationView.reset();
    textEditMenuView.reset();
    textHandlesView.reset();
    messageView.reset();
    endGuis();
    host.reset();

    // Pending image and sound loads finish into libraries that no longer exist, so they drop their result.
    images.reset();
    sounds.reset();
    videos.reset();
    themeFiles->clear();
    shownFamilies.clear();
    libraryRevision.reset();

    surfaces.clear();
    contextSources = {};
    events.clear();
    context.reset();
    nativeViews.reset();
    nativeViewsService = {};
    router.reset();
    layers.clear();
    fileDrag.reset();
    debugLayer.reset();
    guiLayer.reset();
    backend.reset();

    // The kinds and the editors that scripts added hold functions of their runtime, which closes after the plugins stop.
    if (components) {
        components->removeAdded();
    }

    engine.getService<input::AppTextField>().setTakenOver(false);
    owner = nullptr;
    pluginLifetime = {};
}

// The nodes of every GUI go while their kinds and what they draw with still exist, so what a script or an app holds afterwards is an ended GUI. An app may mount a GUI that it made itself, so the mounted GUIs end first.
void Ui::endGuis() {
    if (host) {
        for (const std::shared_ptr<ui::GuiHost::Mounted>& entry : host->getGuis()) {
            entry->gui->end();
        }
    }

    guis.forEach([](ui::Gui& gui) { gui.end(); });
    guis.clear();
}

ui::Backend& Ui::getBackend() {
    if (!backend) {
        throw std::logic_error("The UI plugin has not started.");
    }

    return *backend;
}

void Ui::addLayer(std::shared_ptr<ui::Layer> layer, core::Lifetime lifetime) {
    if (owner == nullptr) {
        throw std::logic_error("The UI plugin has not started.");
    }

    layers.add(std::move(layer), std::move(lifetime));
    owner->requestRedraw();
}

bool Ui::removeLayer(const ui::Layer& layer) {
    if (&layer == guiLayer.get()) {
        throw std::invalid_argument("The layer of the GUIs of the app stays in the layer stack while the UI runs.");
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

const ui::GuiLayer& Ui::getGuiLayer() const {
    if (!guiLayer) {
        throw std::logic_error("The UI plugin has not started.");
    }

    return *guiLayer;
}

ui::DebugLayer& Ui::getDebugLayer() {
    if (!debugLayer) {
        throw std::logic_error("The UI plugin has not started.");
    }

    return *debugLayer;
}

// While a surface holds the keys, the keys, the text and the other input without a pointer go to it, and a released key reaches every router, so no key stays down where the keys moved away from.
void Ui::event(const platform::Event& input) {
    if (input.type == platform::Event::Type::KeyUp) {
        for (const std::unique_ptr<ui::SurfaceRunner>& runner : surfaces) {
            runner->queue(input);
        }

        router.queue(input);
        return;
    }

    if (focusedSurface != nullptr && !input.isPointer()) {
        focusedSurface->queue(input);
        return;
    }

    router.queue(input);
}

void Ui::followTurn(math::Vec2 size) {
    const bool wide = size.x > size.y;
    if (std::exchange(landscape, wide) != wide) {
        router.queueCancel(ui::InputRouter::Presses::OnScreen);
    }
}

void Ui::receiveOutputInput(const platform::Event& input) {
    for (const std::unique_ptr<ui::SurfaceRunner>& runner : surfaces) {
        const std::shared_ptr<platform::Output>& output = runner->getSurface()->getOutput();
        if (output && output->getId() == input.output) {
            runner->queuePointer(input);
            return;
        }
    }
}

// The layers whose owner ended leave before the input reaches them, and the input of every frame reaches the layers, a frame that draws nothing included, as it reaches the game.
void Ui::handleInput(core::Engine&, const core::Plugin::StageContext&) {
    layers.removeEnded();
    router.handleQueued();
    guiLayer->advance(elapsed);
    forEachSurface([](ui::SurfaceRunner& runner) { runner.handleInput(); });
}

ui::Navigation& Ui::getNavigation() {
    if (!navigation) {
        throw std::logic_error("The UI plugin has not started.");
    }

    return *navigation;
}

ui::ImageLibrary& Ui::getImages() {
    return *images;
}

ui::Context& Ui::getContext() {
    if (!context) {
        throw std::logic_error("The UI plugin has not started.");
    }

    return *context;
}

void Ui::beginFrame(core::Engine& engine, const core::Plugin::StageContext&) {
    // The UI runs a frame only when the frame draws, so a frame that draws nothing, such as while native UI covers the app, keeps the GUIs and the focus that the remote of a TV moves on from.
    if (!engine.isDrawing()) {
        return;
    }

    syncFonts(engine);

    // The UI keeps real time, so menus still animate while the time scale pauses the world, and its time is the time of the frames that could draw, which passes while an app that redraws on change skips frames, so what waits for a moment finds it in the frame that comes then.
    const auto delta = static_cast<float>(engine.getClock().getUnscaledDelta());
    elapsed = engine.getFrames().getTime();
    drawBegun = false;
    currentDrawn = false;
    host->beginFrame();
    items.beginFrame();
    const core::SceneManager* scenes = engine.findService<core::SceneManager>();
    const bool blocked = engine.isHalted() || (scenes != nullptr && scenes->isInputBlocked());
    navigationInput.update(*engine.getService<input::ActionMaps>().getDefault(), engine.getService<input::Input>(), engine.getService<input::VirtualInput>(), guiLayer->getHeldKeys(), blocked, getFocusOwner() == ui::FocusNavigator::Owner::PlayArea);
    const graphics::Viewport& viewport = engine.getService<graphics::Viewport>();
    const math::Vec2 pixelsPerUnit = viewport.getPixelsPerUnit();
    backend->setScale(scaling.resolve(std::min(pixelsPerUnit.x, pixelsPerUnit.y), engine.getWindow().getPixelDensity(), viewport.getVisibleRect().getSize()));

    // The UI follows the accessibility settings of the system: its theme switches with the contrast, the transparency and the colors the system forces, and its text scales along the curve of the system unless the app set a scale.
    const platform::AccessibilitySettings& settings = engine.getAccessibility().getSettings();
    const std::optional<platform::SystemColors>& forced = forcedColors ? forcedColors : settings.forcedColors;
    motionReduced = settings.reducedMotion;
    const input::GestureRecognizer* gestures = engine.findService<input::GestureRecognizer>();
    const input::PressTimes pressTimes = settings.getPressTimes();
    const input::GestureRecognizer::Settings recognized = input::GestureRecognizer::getActing(gestures, pressTimes);
    backend->setPressSeries(recognized.getPressSeries());
    const platform::SystemInfo& info = engine.getSystem().getInfo();
    const float slopPoints = ui::GestureArena::chooseSlop(info.touchSlop);
    backend->setTouch(ui::FlingLimits::choose(info), slopPoints);
    if (settings.highContrast != shownHighContrast || settings.reducedTransparency != shownOpaque || forced != shownForcedColors) {
        applyTheme({.highContrast = settings.highContrast, .reducedTransparency = settings.reducedTransparency, .forcedColors = forced}, {});
    }

    replacedThemes.clear();
    noticeThemes();
    advanceThemeMotion(delta);
    const platform::TextCurve textCurve = textScale ? platform::TextCurve::uniform(*textScale) : settings.textCurve;
    const ui::StyleKey forcing = shownForcedColors ? ui::StyleKey::of(ui::StyleKey::Condition::ForcedColors) : ui::StyleKey();
    const ui::StyleKey conditions = getSystemConditions(engine) | forcing;
    context->setTextScale(textCurve);
    context->setSystemConditions(conditions);

    // The screen reads the navigation of the player as idle while a surface holds the keys.
    const ui::NavigationInput& screenNavigation = focusedSurface != nullptr ? idleNavigation : navigationInput;
    router.handleActions(screenNavigation);
    guiLayer->beginFrame(delta, viewport, engine.getService<input::Input>(), screenNavigation, router);
    guiLayer->trackPointer(backend->getPointer().getPosition(), backend->getPointer().isFingerLike());
    context->noticeScreen(backend->getDensity(), backend->getPointsPerUnit());
    router.setMapping(&viewport, backend->getOrigin(), backend->getScale());
    router.setTime(elapsed);

    context->setLongPressDuration(pressTimes.longPressDuration);
    context->setTouchTarget(ui::GuiLayer::chooseTouchTarget(info.touchTarget));
    const ui::GuiLayer::Settings made{.longPressDuration = context->getLongPressDuration(), .swipeMinDistance = recognized.swipeMinDistance, .swipeMaxDuration = recognized.swipeMaxDuration, .slopPoints = slopPoints, .touchTarget = context->getTouchTarget()};
    guiLayer->configure(backend->getPointsPerUnit(), made);
    focus.setLongPressDuration(made.longPressDuration);

    noticeLayoutSources();
    inspector.beginFrame();
    context->beginFrame(elapsed, delta);
    images->beginFrame(elapsed);

    // Text reads in the current language, and an automatic direction takes the one that language declares.
    const localization::CatalogsClient catalogs = engine.findClient<localization::CatalogsClient>();
    const std::string_view language = catalogs.isPresent() ? catalogs.getLanguage() : std::string_view{};
    const bool rightToLeft = !language.empty() && catalogs.isRightToLeft(language);
    const text::Direction resolved = direction == text::Direction::Auto ? (rightToLeft ? text::Direction::RightToLeft : text::Direction::LeftToRight) : direction;
    context->setBaseWriting(resolved, std::string(language));
    focus.update(screenNavigation, backend->getKeys(), guiLayer->getWithheldActions(), engine.getService<input::Input>().getLastDevice(), engine.getWindow().hasPointerDevice(), backend->getPointer());

    const ui::SurfaceRunner::Frame frame{.delta = delta, .elapsed = elapsed, .navigation = navigationInput, .textCurve = textCurve, .conditions = conditions, .direction = resolved, .language = language, .gestures = made, .touchTarget = ui::GuiLayer::chooseTouchTarget(info.touchTarget)};
    forEachSurface([this, &engine, &frame](ui::SurfaceRunner& runner) { runner.beginFrame(engine, frame, &runner == focusedSurface); });

    // The actions of screen readers reach the elements of the last frame, of the screen and of the surfaces, once the focus of each started its frame, and the trees forget them once they start the elements of this one.
    platform::Accessibility& accessibility = engine.getAccessibility();
    ui::AccessibilityTree& tree = context->getAccessibility();
    accessibility.takeRequests(accessibilityRequests);

    for (const platform::Accessibility::Request& request : accessibilityRequests) {
        if (!blocked || !ui::AccessibilityActions::isPress(request.action)) {
            perform(request);
        }
    }

    // The groups of the mirror of the outputs take their label from the texts of the app, as the language changes.
    const std::uint64_t texts = context->getTextRevision();
    if (mirrorTexts != texts) {
        mirrorTexts = texts;
        accessibility.setOutputMirrorLabel(context->getText(ui::EngineTexts::Id::OutputMirror));
    }

    tree.setEnabled(accessibility.isTreeWanted());
    tree.beginFrame();

    for (const std::unique_ptr<ui::SurfaceRunner>& runner : surfaces) {
        runner->beginTree(tree.isEnabled());
    }

    // The bounds that the app reads while it updates agree with the screen of this frame, since the GUIs lay out again as soon as the screen changed.
    host->layoutAhead();
    forEachSurface([this](ui::SurfaceRunner& runner) { runner.layoutAhead(*host, *images); });
}

// An action reaches the element of the screen or of the surface whose tree holds it.
void Ui::perform(const platform::Accessibility::Request& request) {
    if (ui::AccessibilityActions::perform(request, {.tree = context->getAccessibility(), .focus = focus, .text = backend->getTextSession(), .router = router, .layer = *guiLayer, .rightToLeft = context->isRightToLeft()})) {
        return;
    }

    bool performed = false;
    forEachSurface([&performed, &request](ui::SurfaceRunner& runner) { performed = performed || runner.perform(request); });
}

// The tree goes to the platform once every plugin drew its UI, so the windows of the debug tools join the GUIs of the app in it. A frame that showed a GUI for the first time or that waits for a picture is incomplete, so the splash screen stays until the next frame.
void Ui::endFrame(core::Engine& engine, const core::Plugin::StageContext&) {
    if (std::exchange(currentDrawn, false)) {
        publishAccessibility(engine);
    }

    const bool awaiting = isAwaitingPictures();
    if (host->hasAppeared() || awaiting) {
        engine.getFrames().markIncomplete();
    }
}

// A picture that takes longer than the bound, such as one of a slow network, shows once it arrives, so it never holds the splash screen of an app that is ready.
bool Ui::isAwaitingPictures() noexcept {
    if (!images->isWaiting()) {
        awaitedSince.reset();
        return false;
    }

    if (!awaitedSince) {
        awaitedSince = elapsed;
    }

    return elapsed - *awaitedSince < kPictureWait;
}

// The tree goes to the platform in framebuffer pixels, which screen readers outline on the screen, and the offsets of the areas that scroll take the same scale without the move of the origin. The elements of the surfaces that the app shows on the screen join it where they show, and the focus of the surface that holds the keys is the focus of the tree.
void Ui::publishAccessibility(core::Engine& engine) {
    ui::AccessibilityTree& tree = context->getAccessibility();
    if (!tree.isEnabled()) {
        return;
    }

    tree.endFrame(focusedSurface != nullptr ? 0 : focus.getFocusedTarget());
    for (const std::unique_ptr<ui::SurfaceRunner>& runner : surfaces) {
        runner->showOnScreen(tree, *backend);
    }

    const graphics::Viewport& viewport = engine.getService<graphics::Viewport>();
    const math::Vec2 origin = viewport.toFramebuffer(backend->toDesign({}));
    for (platform::AccessibilityElement& element : tree.getElements()) {
        element.bounds = toFramebuffer(viewport, element.bounds);
        element.box = toFramebuffer(viewport, element.box);
        element.offset = viewport.toFramebuffer(backend->toDesign(element.offset)) - origin;
    }

    engine.getAccessibility().publish(tree.getElements(), tree.getFocused());
}

// The current view ends the frame of the UI, so every GUI drew and the views lie in framebuffer pixels, where the platform places them, with the content of the GUIs over them in their overlays.
void Ui::publishNativeViews(core::Engine& engine) {
    const graphics::Viewport& viewport = engine.getService<graphics::Viewport>();
    const math::Vec2 origin = viewport.toFramebuffer(backend->toDesign({}));
    const math::Vec2 unit = viewport.toFramebuffer(backend->toDesign({1.0F, 1.0F}));
    nativeViews->publish({.origin = origin, .scale = unit - origin}, engine.getService<haylen::graphics2d::Renderer2D>(), *backend);
}

math::Rect2D Ui::toFramebuffer(const graphics::Viewport& viewport, const math::Rect2D& rect) const {
    const math::Vec2 min = viewport.toFramebuffer(backend->toDesign(rect.getMin()));
    const math::Vec2 max = viewport.toFramebuffer(backend->toDesign(rect.getMax()));
    return math::Rect2D::fromMinMax(min, max);
}

// The navigation moves on with the real time of the UI, after the events of the GUIs, so a screen that a handler pushes starts its transition in this frame.
void Ui::update(core::Engine& engine, const core::Plugin::StageContext&) {
    endSurfaces();
    unmountEnded();
    deliverEvents();
    if (std::exchange(backRequested, false)) {
        navigation->goBackByPress();
    }

    const ui::PresentationView::Requests requests = presentationView->takeRequests();
    if (const std::shared_ptr<ui::Presentation> tapped = requests.tapped.lock()) {
        static_cast<void>(tapped->dismissByPerson());
    }

    if (const std::shared_ptr<ui::Presentation> released = requests.released.lock()) {
        released->release(requests.speed);
    }

    if (const std::shared_ptr<ui::Presentation> cycled = requests.cycled.lock(); cycled && !cycled->isDismissed()) {
        cycled->setDetent((cycled->getDetent() + 1) % cycled->getOptions().detents.size());
    }

    edgeBackView->update();
    navigation->update(static_cast<float>(engine.getClock().getUnscaledDelta()));
}

// The screens draw their world in the view of the current scenes alone, so a view that shows other scenes, such as the scenes that a transition leaves, draws none of them again.
void Ui::render(core::Engine&, const core::Plugin::StageContext& stage) {
    if (!stage.view->current) {
        return;
    }

    navigation->render();
}

void Ui::deliverEvents() {
    // Handlers may mount or unmount GUIs, so the loop walks a copy and skips GUIs that are gone.
    delivering.clear();
    for (const std::shared_ptr<ui::GuiHost::Mounted>& entry : host->getGuis()) {
        delivering.push_back(entry->gui);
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

// The events of the engine join the log of the inspector as the nodes draw, and those that a kind added while the app runs reports join it here, since such a node reports them between two frames as well.
void Ui::deliver(ui::Gui& gui, const ui::NodeEvent& event) {
    if (const auto* told = event.as<ui::KindEvent>()) {
        getContext(gui).getInspector().logEvent(told->getKind(), event);
    }

    events.emit(gui, event);
}

// An event delivered at once runs inside whatever changed the GUI, so a failing handler goes to the error screen instead of stopping that change halfway.
void Ui::deliverAtOnce(ui::Gui& gui, const ui::NodeEvent& event) {
    owner->runReporting([&] { deliver(gui, event); });
}

// Every view draws the GUIs of its scenes, a view that leaves through a transition into its own image before the frame ends, a view that a loading view covers on the screen before that view draws, and the current view also the GUIs that belong to no scene, which ends the frame. During an effect that shows both scenes, such as a slide, the GUIs of no scene wait for the view of the effect, which draws them on the screen above it, so the bars of an app stay in place while its pages change. The frame tells which view is the current one and which one draws an effect, since a plugin may provide the views, and the scene manager tells which scenes it shows in the view, none in an app without scenes. The profiler measures the layout and drawing of the GUIs of every view in the scope `ui` under `render`.
void Ui::renderUi(core::Engine& engine, const core::Plugin::StageContext& stage) {
    const debug::ProfileScope scope(engine.getProfiler(), "ui");
    core::SceneManager* scenes = engine.findService<core::SceneManager>();
    const core::SceneView* view = scenes != nullptr ? scenes->findView(stage.view->current) : nullptr;
    ui::Backend& drawing = getBackend();
    if (stage.view->effect && !stage.view->current) {
        drawing.renderPanes(engine.getService<haylen::graphics2d::Renderer2D>(), host.get());
        return;
    }
    if (!drawing.isFrameActive()) {
        return;
    }

    if (!drawBegun) {
        drawBegun = true;
        pixelReads->render(engine.getService<haylen::graphics2d::Renderer2D>(), engine.getGraphics());
        drawing.noticeSafeArea(engine.getService<graphics::Viewport>());
        nativeViews->beginFrame();
        host->beginDraw();
    }

    if (stage.view->current) {
        drawCurrent(engine, view);
    } else if (view != nullptr && !view->scenes.empty()) {
        if (view->covered) {
            host->drawCovered(engine, *view);
        } else {
            host->drawLeaving(engine, *view);
        }
    }
}

void Ui::drawSurfaces(core::Engine& engine, const core::Plugin::StageContext&) {
    if (!engine.isDrawing() || surfaces.empty()) {
        return;
    }

    const debug::ProfileScope scope(engine.getProfiler(), "uiSurfaces");
    haylen::graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
    forEachSurface([this, &renderer](ui::SurfaceRunner& runner) { runner.draw(*host, *images, renderer); });
}

void Ui::forEachSurface(core::FunctionRef<void(ui::SurfaceRunner&)> visit) {
    const std::size_t count = surfaces.size();
    for (std::size_t index = 0; index < count; ++index) {
        visit(*surfaces[index]);
    }
}

void Ui::drawCurrent(core::Engine& engine, const core::SceneView* view) {
    host->drawCurrent(engine, view, safeAreaVisible);
    currentDrawn = true;
    publishNativeViews(engine);

    ui::Backend& drawing = getBackend();
    engine.getService<input::AppTextField>().setTakenOver(drawing.getTextSession().isActive());
    context->applyControls(engine.getService<input::VirtualInput>());

    // The action map of the next frame ignores mouse buttons while the interface owns the pointer, so a click on a button never reaches gameplay, and it leaves the presses the interface answers itself to the interface, such as the cancel that closes a popup. A finger that lands on a touch control from now on belongs to the touch controls.
    engine.getService<input::Input>().setPointerCaptured(isUsingPointer());
    engine.getService<input::Input>().setScrollCaptured(isUsingWheel());
    engine.getService<input::Input>().setControlAreas(drawing.getTouchControls());
    engine.getService<input::ActionMaps>().setCapture(getCapture());
}

// A picture whose pixels the app keeps as an `image` asset answers from them at once, and any other picture reads its pixel back from the texture that the UI draws it with at its natural size.
void Ui::readPixel(std::string_view path, int x, int y, ui::Context::PixelRead done, core::Lifetime lifetime) {
    const math::Vec2 natural = images->getSize(path, getImageFilter());
    if (x < 0 || y < 0 || static_cast<float>(x) >= natural.x || static_cast<float>(y) >= natural.y) {
        done(std::nullopt, false);
        return;
    }

    const bool file = !ui::ImageLibrary::isNamed(path) && !images->isVector(path);
    const std::optional<std::shared_ptr<graphics::Image>> kept = file ? owner->getAssets().find<std::shared_ptr<graphics::Image>>("image", path) : std::nullopt;
    if (kept && *kept && x < (*kept)->getWidth() && y < (*kept)->getHeight()) {
        done((*kept)->getPixel(x, y), false);
        return;
    }

    const graphics::Texture texture = images->getTexture(path, getImageFilter(), 1.0F);
    if (!texture.isValid()) {
        done(std::nullopt, false);
        return;
    }

    // clang-format off
    pixelReads->add(texture, {static_cast<float>(x), static_cast<float>(y), 1.0F, 1.0F}, [done = std::move(done)](std::optional<math::Color> color) {
        done(color, true);
    }, std::move(lifetime));
    // clang-format on
}

// A plugin that replaces the 2D graphics of the engine keeps its draw lists itself.
std::shared_ptr<const haylen::graphics2d::DrawList2D> Ui::getDrawList(core::Engine& engine, HaylenHandle list) {
    const auto* graphics = engine.findService<haylen::graphics2d::Graphics2DPlugin>();
    if (graphics == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "This app leaves out the plugin \"haylen.graphics2d\", so the UI draws no draw list.");
    }

    return graphics->getDrawList(list);
}

std::shared_ptr<platform::EmbeddedRuntime> Ui::findRuntime(core::Engine& engine, std::uint64_t id) {
    platform::EmbeddedRuntimesPlugin* runtimes = engine.findService<platform::EmbeddedRuntimesPlugin>();
    return runtimes != nullptr ? runtimes->find(id) : nullptr;
}

const ui::Context& Ui::getKeysContext() const noexcept {
    return focusedSurface != nullptr ? focusedSurface->getContext() : *context;
}

const ui::FocusNavigator& Ui::getKeysFocus() const noexcept {
    return focusedSurface != nullptr ? focusedSurface->getFocus() : focus;
}

void Ui::clearFocus() {
    focus.clear();
    for (const std::unique_ptr<ui::SurfaceRunner>& runner : surfaces) {
        runner->getFocus().clear();
    }
}

ui::FocusNavigator::Owner Ui::getFocusOwner() const noexcept {
    return getKeysFocus().getOwner();
}

// A text field that edits takes every key, also one that the app draws, and a control that listens for a binding or shows an embedded app takes every key and gamepad. A control with the focus takes every navigation action and Tab, a play area with the focus leaves the directions, accept and menu to the game, and the UI otherwise takes the presses it answers itself. The GUIs of the surface that holds the keys take them the same way in place of those of the screen.
input::ActionMap::Capture Ui::getCapture() const {
    using Action = ui::NavigationInput::Action;
    const ui::GuiLayer& layer = focusedSurface != nullptr ? focusedSurface->getGuiLayer() : *guiLayer;
    const ui::GuiLayer::Focused focused = layer.findFocused();
    const bool holding = focused.node != nullptr && focused.node->holdsKeysAndGamepads();
    input::ActionMap::Capture capture{.keyboard = holding || getKeysContext().getBackend().isEditingText() || owner->getService<input::AppTextField>().isEditing()};
    // A node that holds the keys and the gamepads, such as a key capture that listens or the view of an embedded app, hears every gamepad, and the navigation the gamepads that the UI hears.
    if (holding) {
        capture.buttons.set();
        capture.axes.set();
        capture.gamepads.set();
    } else {
        for (std::size_t index = 0; index < input::Input::kMaxGamepads; ++index) {
            capture.gamepads.set(index, navigationInput.readsGamepad(index));
        }
    }

    if (getFocusOwner() != ui::FocusNavigator::Owner::None) {
        capture.keys.set(static_cast<std::size_t>(input::Key::Tab));
    }

    for (std::size_t index = 0; index < ui::NavigationInput::kActionCount; ++index) {
        const auto action = static_cast<Action>(index);
        if (answers(action)) {
            addCapture(capture, navigationInput.getBindings(action));
        }
    }

    // The keys that nodes hold, and the keys and actions that the nodes from the focus out name, stay with the UI.
    capture.keys |= layer.getHeldKeys();
    for (const ui::Component* node = focused.node; node != nullptr; node = node->getAround()) {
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
bool Ui::answers(ui::NavigationInput::Action action) const {
    using Action = ui::NavigationInput::Action;
    const ui::FocusNavigator& keys = getKeysFocus();
    const bool control = keys.getOwner() == ui::FocusNavigator::Owner::Control;
    switch (action) {
    case Action::Accept:
        return keys.answersAccept();
    case Action::Cancel:
        return keys.answersCancel() || navigation->canGoBack();
    case Action::Focus:
        return keys.answersFocus();
    case Action::Left:
    case Action::Right:
    case Action::Up:
    case Action::Down:
        return control || keys.answersDirections();
    case Action::Menu:
    case Action::PagePrevious:
    case Action::PageNext:
    case Action::First:
    case Action::Last:
        return control;
    }

    return false;
}

void Ui::addCapture(input::ActionMap::Capture& capture, const std::vector<input::ActionMap::Binding>& bindings) {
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
            capture.axes.set(static_cast<std::size_t>(binding.gamepadStick == input::GamepadStick::Right ? input::GamepadAxis::RightX : input::GamepadAxis::LeftX));
            capture.axes.set(static_cast<std::size_t>(binding.gamepadStick == input::GamepadStick::Right ? input::GamepadAxis::RightY : input::GamepadAxis::LeftY));
            break;
        default:
            break;
        }
    }
}

std::shared_ptr<ui::Gui> Ui::createGui(const core::Json& tree, ui::Placement placement) {
    auto gui = std::make_shared<ui::Gui>(getComponents(), tree, placement);
    guis.add(gui);
    return gui;
}

void Ui::mount(std::shared_ptr<ui::Gui> gui) {
    mount(std::move(gui), MountOptions());
}

void Ui::mount(std::shared_ptr<ui::Gui> gui, MountOptions options) {
    if (gui && gui->getPlacement() == ui::Placement::Region) {
        throw std::invalid_argument("Only the navigation mounts a GUI of the region placement, as the GUI of a screen.");
    }

    if (options.surface != nullptr && options.scene) {
        throw std::invalid_argument("A GUI on a surface draws whenever its surface draws, so it belongs to no scene. Give the GUI a surface or a scene.");
    }

    checkMountable(gui);
    ui::Context& target = options.surface != nullptr ? findRunner(*options.surface).getContext() : *context;
    target.getHandover().give(target, *gui);
    const bool scened = options.scene != nullptr;
    host->add({.gui = gui, .lifetime = std::move(options.owner), .scene = options.scene, .scened = scened, .layer = options.layer, .surface = options.surface});
    attach(gui);
}

std::shared_ptr<ui::Surface> Ui::createSurface(const ui::Surface::Options& options, core::Lifetime lifetime) {
    if (owner == nullptr) {
        throw std::logic_error("The UI plugin has not started.");
    }

    auto surface = std::make_shared<ui::Surface>(owner->getGraphics(), options);
    surfaces.push_back(std::make_unique<ui::SurfaceRunner>(*owner, surface, std::move(lifetime), drag, inspector, contextSources, shownTheme, ui::SurfaceRunner::Views{.service = nativeViewsService, .numbers = nativeViewNumbers}));
    return surface;
}

std::shared_ptr<ui::Surface> Ui::createSurface(std::shared_ptr<platform::Output> output, core::Lifetime lifetime) {
    if (owner == nullptr) {
        throw std::logic_error("The UI plugin has not started.");
    }

    for (const std::unique_ptr<ui::SurfaceRunner>& runner : surfaces) {
        if (output && runner->getSurface()->getOutput() == output && !runner->isEnded()) {
            throw std::invalid_argument("The output shows another surface of the UI. Close that surface first.");
        }
    }

    auto surface = std::make_shared<ui::Surface>(owner->getGraphics(), std::move(output));
    surfaces.push_back(std::make_unique<ui::SurfaceRunner>(*owner, surface, std::move(lifetime), drag, inspector, contextSources, shownTheme, ui::SurfaceRunner::Views{.service = nativeViewsService, .numbers = nativeViewNumbers}));
    return surface;
}

ui::SurfaceRunner& Ui::findRunner(const ui::Surface& surface) const {
    for (const std::unique_ptr<ui::SurfaceRunner>& runner : surfaces) {
        if (runner->getSurface().get() == &surface && !runner->isEnded()) {
            return *runner;
        }
    }

    throw std::invalid_argument("The surface is not open in the UI. Make it with \"ui.newSurface\" and mount before it closes.");
}

bool Ui::pointer(const ui::Surface& surface, const ui::PointerEvent& event) {
    ui::Surface::checkPointer(event);
    return findRunner(surface).handlePointer(event);
}

void Ui::setFocusedSurface(const ui::Surface* value) {
    focusedSurface = value != nullptr ? &findRunner(*value) : nullptr;
}

const ui::Surface* Ui::getFocusedSurface() const noexcept {
    return focusedSurface != nullptr ? focusedSurface->getSurface().get() : nullptr;
}

const ui::Surface* Ui::findSurface(const ui::Gui& gui) const {
    return host ? host->findSurface(gui) : nullptr;
}

// A GUI keeps the context of its surface until it leaves, also once the surface ended.
ui::Context& Ui::getContext(const ui::Gui& gui) {
    const ui::Surface* surface = findSurface(gui);
    for (const std::unique_ptr<ui::SurfaceRunner>& runner : surfaces) {
        if (runner->getSurface().get() == surface) {
            return runner->getContext();
        }
    }

    return getContext();
}

// The GUIs of a surface that ended unmount before the surface leaves, so their last events reach the app and the UI keeps no GUI that names a surface that is gone, and a surface whose owner ended reads as closed.
void Ui::endSurfaces() {
    for (const std::unique_ptr<ui::SurfaceRunner>& runner : surfaces) {
        if (!runner->isEnded()) {
            continue;
        }

        ui::Surface* surface = runner->getSurface().get();
        surface->close();
        drag.leave(runner->getContext().getBackend());
        runner->endTree();
        for (const std::shared_ptr<ui::GuiHost::Mounted>& entry : host->getGuis()) {
            if (entry->surface == surface) {
                ended.push_back(entry->gui);
            }
        }
    }

    for (const std::shared_ptr<ui::Gui>& gui : ended) {
        unmount(*gui);
    }

    ended.clear();
    if (focusedSurface != nullptr && focusedSurface->isEnded()) {
        focusedSurface = nullptr;
    }

    // A surface that ended while the GUIs left, inside a listener, keeps its runner until its own GUIs left in the next update.
    std::erase_if(surfaces, [this](const std::unique_ptr<ui::SurfaceRunner>& runner) { return runner->isEnded() && !host->hasGuis(*runner->getSurface()); });
}

// Unmounting runs listeners that may mount and unmount GUIs, so the GUIs that leave are taken first, into storage that the next update reuses.
void Ui::unmountEnded() {
    for (const std::shared_ptr<ui::GuiHost::Mounted>& entry : host->getGuis()) {
        if (entry->lifetime.isEnded()) {
            ended.push_back(entry->gui);
        }
    }

    for (const std::shared_ptr<ui::Gui>& gui : ended) {
        unmount(*gui);
    }

    ended.clear();
}

// The GUI of a screen of a stack belongs to the scene of the GUI of its area and draws right after that GUI, and the GUI of a presentation belongs to no scene and draws above every other GUI.
void Ui::mountScreen(const ui::Screen& screen, const ui::Region* region) {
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

void Ui::moveScreen(const ui::Gui& gui, const ui::Region& region) {
    host->moveScreen(gui, region);
}

void Ui::checkMountable(const std::shared_ptr<ui::Gui>& gui) const {
    if (owner == nullptr) {
        throw std::logic_error("The UI plugin has not started.");
    }

    if (!gui || host->isMounted(*gui)) {
        throw std::invalid_argument("Only a GUI that is not mounted can be mounted.");
    }
}

// A GUI that comes or goes changes the screen, so an app that redraws on change draws the next frame.
void Ui::attach(const std::shared_ptr<ui::Gui>& gui) {
    gui->attach([this](ui::Gui& target, const ui::NodeEvent& event) { deliverAtOnce(target, event); });
    owner->requestRedraw();
    owner->getEvents().emit(GuiMounted{.gui = gui});
}

// GUIs are only mounted while the plugin runs, so a GUI that is found has an engine to report to.
bool Ui::unmount(const ui::Gui& gui) {
    if (!host) {
        return false;
    }

    // The host knows the surface of the GUI, and so the context it drew with, only while the GUI is mounted.
    ui::Context& drawnWith = getContext(gui);
    const std::shared_ptr<ui::Gui> unmounted = host->remove(gui);
    if (!unmounted) {
        return false;
    }

    focus.forget(*unmounted);
    for (const std::unique_ptr<ui::SurfaceRunner>& runner : surfaces) {
        runner->forget(*unmounted);
    }

    const ui::EventQueue unmounts = unmounted->detach(drawnWith);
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

void Ui::checkRegion(const ui::Region& region) const {
    static_cast<void>(host->findRegionHost(region));
}

bool Ui::isMounted(const ui::Gui& gui) const {
    return host && host->isMounted(gui);
}

std::shared_ptr<ui::Gui> Ui::findMounted(const ui::Gui* gui) const {
    return host ? host->findMounted(gui) : nullptr;
}

std::size_t Ui::countMounted() const noexcept {
    return host ? host->getGuis().size() : 0;
}

void Ui::collectMounted(std::vector<std::shared_ptr<ui::Gui>>& out) const {
    out.clear();
    if (!host) {
        return;
    }

    for (const std::shared_ptr<ui::GuiHost::Mounted>& entry : host->getGuis()) {
        out.push_back(entry->gui);
    }
}

void Ui::collectViews(std::vector<View>& out) const {
    out.clear();
    if (!context) {
        return;
    }

    out.push_back({.context = context.get()});
    for (const std::unique_ptr<ui::SurfaceRunner>& runner : surfaces) {
        if (runner->isDrawing()) {
            out.push_back({.context = &runner->getContext(), .surface = runner->getSurface()});
        }
    }
}

Ui::FrameStats Ui::getLastStats() const {
    FrameStats stats;
    // clang-format off
    const auto add = [&stats](const ui::Context& view) {
        stats.layout += view.getLastLayoutStats();
        stats.style += view.getLastStyleStats();
        stats.paint += view.getLastPaintStats();
    };
    // clang-format on
    if (context) {
        add(*context);
    }

    for (const std::unique_ptr<ui::SurfaceRunner>& runner : surfaces) {
        if (runner->isDrawing()) {
            add(runner->getContext());
        }
    }

    return stats;
}

// A GUI lays out as it draws for the first time, so the code of the app that places the world around its nodes finds their bounds only from the next frame. A picture that is still loading leaves its place empty.
bool Ui::isComplete(const ui::Gui& gui) const {
    return host->isComplete(gui);
}

ui::StyleKey Ui::getSystemConditions(core::Engine& engine) {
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

ui::StyleKey Ui::getPlatformConditions(const platform::SystemInfo& info) {
    using Condition = ui::StyleKey::Condition;
    using Kind = platform::SystemInfo::DeviceKind;

    // A desktop and a browser point with a mouse or a trackpad that hovers, a phone, a tablet, a watch and a car with a finger, a headset with a pinch or a ray that acts as one, and a TV moves the focus with its remote.
    ui::StyleKey conditions;
    if (info.deviceKind == Kind::Desktop || info.deviceKind == Kind::Browser) {
        conditions = ui::StyleKey::of(Condition::FinePointer) | ui::StyleKey::of(Condition::HoverCapable);
    } else if (info.deviceKind != Kind::Tv) {
        conditions = ui::StyleKey::of(Condition::CoarsePointer);
    }

    if (info.deviceKind == Kind::Watch) {
        conditions |= ui::StyleKey::of(Condition::Watch);
    } else if (info.deviceKind == Kind::Car) {
        conditions |= ui::StyleKey::of(Condition::Car);
    } else if (info.deviceKind == Kind::Headset) {
        conditions |= ui::StyleKey::of(Condition::Headset);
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
    case platform::SystemInfo::Os::VisionOs:
        return conditions | ui::StyleKey::of(Condition::Visionos);
    case platform::SystemInfo::Os::Android:
        return conditions | ui::StyleKey::of(info.deviceKind == Kind::Tv ? Condition::AndroidTv : Condition::Android);
    case platform::SystemInfo::Os::Web:
        return conditions | ui::StyleKey::of(Condition::Web);
    case platform::SystemInfo::Os::Port:
        return conditions;
    }

    return conditions;
}

void Ui::checkComponentStyles(const ui::Theme& theme) const {
    for (const auto& [kind, styles] : theme.getComponentStyles()) {
        const ui::KindDescriptor* descriptor = components->findKind(kind);
        if (descriptor == nullptr) {
            throw std::invalid_argument("The theme \"" + theme.getName() + "\" styles the component \"" + kind + "\", which the UI does not know.");
        }

        const std::string path = "theme.components." + kind;
        if (styles.style) {
            styles.style->requireKind(*descriptor, path);
        }

        for (const auto& [variant, style] : styles.variants) {
            style->requireKind(*descriptor, path + ".variants." + variant);
        }
    }
}

core::Connection Ui::addTheme(ui::Theme theme, core::Lifetime lifetime) {
    core::Connection connection = placeTheme(std::make_shared<const ui::Theme>(std::move(theme)), std::move(lifetime));
    noticeThemes();
    return connection;
}

core::Connection Ui::placeTheme(const std::shared_ptr<const ui::Theme>& theme, core::Lifetime lifetime) {
    if (theme->getName() == ui::Theme::kDebugName) {
        throw std::invalid_argument("The theme name \"debug\" belongs to the windows of the debug tools. Give the theme another name.");
    }

    if (components) {
        checkComponentStyles(*theme);
    }

    const std::string& name = theme->getName();
    core::Connection connection = themes.put(name, theme, std::move(lifetime));
    answeredThemes.try_emplace(name, theme);
    if (sounds) {
        sounds->load(*theme);
    }

    return connection;
}

void Ui::noticeThemes() {
    themeFiles->follow();
    const std::uint64_t revision = themes.getRevision();
    if (!context || revision == themesRevision) {
        return;
    }

    // The themes over the ones that changed build again first, so each name changes what shows once.
    // clang-format off
    derivedThemes->follow(themes, [this](const core::JsonReader& definition, const ui::Theme& base) {
        std::shared_ptr<const ui::Theme> built = buildTheme(*owner, definition, base);
        checkComponentStyles(*built);
        sounds->load(*built);
        return built;
    });
    // clang-format on
    themesRevision = themes.getRevision();
    const std::shared_ptr<const ui::Theme>& standard = *themes.find(kDefaultTheme);
    for (auto& [name, answered] : answeredThemes) {
        const std::shared_ptr<const ui::Theme>* found = themes.find(name);
        const std::shared_ptr<const ui::Theme>& answering = found != nullptr ? *found : standard;
        if (answered == answering) {
            continue;
        }

        changeTheme(ui::Theme::compare(*answered, *answering));
        replacedThemes.push_back(std::exchange(answered, answering));
    }

    const bool missing = themes.find(themeName) == nullptr;
    if (missing && !themeMissing) {
        core::Log::warning("The UI draws the theme \"{}\", since the theme \"{}\" that the app chose left. It shows again once a theme of that name is added.", kDefaultTheme, themeName);
    }

    themeMissing = missing;
    if (findChosenTheme() != builtTheme || findVariantTheme() != builtVariant) {
        applyTheme({.highContrast = shownHighContrast, .reducedTransparency = shownOpaque, .forcedColors = shownForcedColors}, {});
    }
}

void Ui::changeTheme(const ui::Theme::Changes& changes) {
    if (!components) {
        return;
    }

    context->changeTheme(changes, *components);
    for (const std::unique_ptr<ui::SurfaceRunner>& runner : surfaces) {
        runner->getContext().changeTheme(changes, *components);
    }
}

graphics::Texture::Filter Ui::getImageFilter() const noexcept {
    return getTheme().getImageFilter().value_or(owner->getGraphics().getDefaultFilter());
}

void Ui::setTheme(std::string_view name, const ThemeTransition& transition) {
    const ui::Theme* chosen = findTheme(name);
    if (chosen == nullptr) {
        throw std::invalid_argument("The UI has no theme named \"" + std::string(name) + "\".");
    }

    const std::string& variant = chosen->getHighContrast();
    if (!variant.empty() && findTheme(variant) == nullptr) {
        throw std::invalid_argument("The theme \"" + std::string(name) + "\" names the high contrast theme \"" + variant + "\", which the UI does not know.");
    }

    themeName = chosen->getName();
    themeMissing = false;
    const platform::AccessibilitySettings settings{.highContrast = shownHighContrast, .reducedTransparency = shownOpaque, .forcedColors = shownForcedColors};
    applyTheme(settings, transition);
}

const std::shared_ptr<const ui::Theme>& Ui::findChosenTheme() const {
    const std::shared_ptr<const ui::Theme>* chosen = themes.find(themeName);
    return chosen != nullptr ? *chosen : *themes.find(kDefaultTheme);
}

std::shared_ptr<const ui::Theme> Ui::findVariantTheme() const {
    const std::string& name = findChosenTheme()->getHighContrast();
    const std::shared_ptr<const ui::Theme>* variant = shownHighContrast && !name.empty() ? themes.find(name) : nullptr;
    return variant != nullptr ? *variant : nullptr;
}

void Ui::noticeLayoutSources() {
    std::uint64_t sources = images->getRevision() + images->getArrivals() + libraryRevision.value_or(0) + context->getTextRevision() + context->getTextRegistry()->getIconRevision();
    for (const auto& [name, shown] : shownFamilies) {
        sources += shown.revision;
    }

    if (sources != layoutSources) {
        layoutSources = sources;
        context->changeLayoutEnvironment();
        for (const std::unique_ptr<ui::SurfaceRunner>& runner : surfaces) {
            runner->getContext().changeLayoutEnvironment();
        }
    }
}

void Ui::applyTheme(const platform::AccessibilitySettings& settings, const ThemeTransition& transition) {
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

ui::Theme Ui::buildShownTheme() {
    builtTheme = findChosenTheme();
    builtVariant = findVariantTheme();
    const ui::Theme& chosen = *builtTheme;
    ui::Theme built = builtVariant ? *builtVariant : chosen;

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

void Ui::showTheme(const ui::Theme::Changes& changes) {
    context->setTheme(shownTheme);
    if (!components) {
        return;
    }

    context->changeTheme(changes, *components);
    for (const std::unique_ptr<ui::SurfaceRunner>& runner : surfaces) {
        runner->showTheme(shownTheme, changes, *components);
    }
}

// Each frame of a transition shows the theme between its two ends at the eased share of its time, and repaints the kinds that read a value that moves. The values that cannot move switch once the share passes the middle, and the last frame shows the new theme exactly.
void Ui::advanceThemeMotion(float delta) {
    if (!themeMotion) {
        return;
    }

    ThemeMotion& motion = *themeMotion;
    motion.elapsed = std::min(motion.elapsed + delta, motion.transition.duration);
    const float progress = motion.elapsed / motion.transition.duration;
    const ui::Theme::Bezier& easing = motion.transition.ease;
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

const ui::Theme* Ui::findTheme(std::string_view name) const {
    const std::shared_ptr<const ui::Theme>* found = themes.find(name);
    return found != nullptr ? found->get() : nullptr;
}

std::vector<std::string> Ui::getThemes() const {
    std::vector<std::string> names = themes.getNames();
    std::ranges::sort(names);
    return names;
}

Ui::AddedTheme Ui::deriveTheme(core::Engine& engine, const core::JsonReader& definition, std::string_view base, core::Lifetime lifetime) {
    const std::shared_ptr<const ui::Theme>* found = themes.find(base);
    if (found == nullptr) {
        throw std::invalid_argument("The UI has no theme named \"" + std::string(base) + "\" to start from.");
    }

    const std::shared_ptr<const ui::Theme> from = *found;
    const std::shared_ptr<const ui::Theme> theme = buildTheme(engine, definition, *from);
    derivedThemes->requireNoCircle(themes, theme->getName(), base);
    core::Connection connection = placeTheme(theme, std::move(lifetime));
    derivedThemes->add(theme, from, definition, std::string(base), connection);
    noticeThemes();

    // A theme that covers its own base builds again over the one that it covers, once the one of its name before it left.
    const std::shared_ptr<const ui::Theme>* answering = themes.find(theme->getName());
    return {.theme = answering != nullptr ? *answering : theme, .connection = std::move(connection)};
}

std::shared_ptr<const ui::Theme> Ui::buildTheme(core::Engine& engine, const core::JsonReader& definition, const ui::Theme& base) {
    // clang-format off
    ui::Theme read = ui::Theme::fromJson(definition, base, [this, &engine](std::string_view path, graphics::Texture::Options options) {
        return images->isVector(path) ? std::nullopt : std::optional(engine.getAssets().load<graphics::Texture>("texture", path, graphics::TextureAssetOptions::write(options)));
    });
    // clang-format on
    text::FontLibrary& library = engine.getService<text::FontLibrary>();
    const std::shared_ptr<const ui::Theme> theme = themeFonts->bring(library, std::move(read), [&engine](const std::string& file) { return engine.getAssets().load<std::shared_ptr<text::Font>>("font", file); });
    for (std::size_t index = 0; index < ui::Theme::kFontCount; ++index) {
        const std::string& font = theme->getFont(static_cast<ui::Theme::Font>(index)).font;
        if (!library.findFamily(font)) {
            throw std::invalid_argument("The theme \"" + theme->getName() + "\" uses the font \"" + font + "\", which is neither a family of \"text.addFontFamily\" nor listed in \"fontFiles\".");
        }
    }

    for (std::size_t index = 0; index < ui::Theme::kSoundCount; ++index) {
        const ui::Theme::Cue* cue = theme->getSound(static_cast<ui::Theme::Sound>(index));
        if (cue != nullptr && !engine.getAssets().exists(cue->sound)) {
            throw std::invalid_argument("The theme \"" + theme->getName() + "\" plays the sound file \"" + cue->sound + "\", which the package does not hold.");
        }
    }

    return theme;
}

core::Connection Ui::addTheme(core::Engine& engine, const core::JsonReader& definition, std::string_view base, core::Lifetime lifetime) {
    return deriveTheme(engine, definition, base, std::move(lifetime)).connection;
}

core::Connection Ui::loadTheme(core::Engine& engine, std::string_view path, std::string_view base, core::Lifetime lifetime) {
    const std::shared_ptr<const ui::Theme> theme = engine.getAssets().load<std::shared_ptr<const ui::Theme>>("theme", path, core::Json{{"base", base}});
    core::Connection connection = themeFiles->hold(theme, std::move(lifetime));
    noticeThemes();
    return connection;
}

void Ui::addThemeFile(core::Engine& engine, const std::shared_ptr<ui::Theme>& asset, const core::JsonReader& definition, std::string_view base) {
    AddedTheme added = deriveTheme(engine, definition, base);
    *asset = *added.theme;
    themeFiles->add(asset, std::move(added.connection));
}

// The code that a hot reload runs next may mount the GUIs again, so the GUIs that show now keep what the person did to them for the GUIs that take their place.
void Ui::reloadChangedFiles(std::span<const std::string> paths) {
    for (const std::shared_ptr<ui::GuiHost::Mounted>& entry : host->getGuis()) {
        if (entry->screen == nullptr) {
            context->getHandover().keep(*entry->gui);
        }
    }

    for (const std::string& path : paths) {
        const std::string asset = io::Path::findAsset(path);
        if (!asset.empty()) {
            sounds->reload(asset);
        }
    }
}

// The library lists its names only when one starts or stops answering, so a frame that changes no family reads only the revisions of the families it shows. A family that hot reload read again or a name that another family took lays the GUIs out again, through the sources of their layout.
void Ui::syncFonts(core::Engine& engine) {
    text::FontLibrary& library = engine.getService<text::FontLibrary>();
    if (library.getRevision() != libraryRevision) {
        libraryRevision = library.getRevision();
        for (const std::string& name : library.getFamilyNames()) {
            const std::shared_ptr<text::FontFamily> family = library.findFamily(name);
            ShownFamily& shown = shownFamilies[name];
            if (shown.family.lock() != family) {
                shown = ShownFamily{.family = family, .revision = family->getRevision()};
            }
        }
    }

    for (auto& [name, shown] : shownFamilies) {
        if (const std::shared_ptr<text::FontFamily> family = shown.family.lock()) {
            shown.revision = family->getRevision();
        }
    }
}

// Back closes the overlay on top or a dialog, which the UI does itself, and goes back in the navigation of the app while it can. The back of a platform leaves the app only from a screen that the person saw.
bool Ui::isTakingBack() const {
    return !focus.getOverlays().isEmpty() || navigation->isShowingBack() || navigation->canGoBack();
}

// What rests until a known moment asks for the frame of that moment alone.
void Ui::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    core::Frames& frames = engine.getFrames();
    if (isMoving()) {
        frames.requestFrame(pluginLifetime);
        return;
    }

    if (const std::optional<double> wake = backend ? context->getFrameWake() : std::nullopt) {
        frames.requestFrameAfter(pluginLifetime, std::max(0.0, *wake - frames.getTime()));
    }
}

bool Ui::isMoving() const {
    if (!backend) {
        return false;
    }

    if (context->isFrameRequested() || backRequested || navigation->isAnimating() || presentationView->hasRequests() || edgeBackView->hasRequest() || layers.isAnimating() || router.hasQueued()) {
        return true;
    }

    if (std::ranges::any_of(surfaces, [](const std::unique_ptr<ui::SurfaceRunner>& runner) { return runner->isMoving(); })) {
        return true;
    }

    return std::ranges::any_of(host->getGuis(), [](const std::shared_ptr<ui::GuiHost::Mounted>& entry) { return entry->gui->hasEvents(); });
}

bool Ui::isCovering(math::Vec2 point) const {
    return backend != nullptr && router.isCovering(backend->toUi(point));
}

bool Ui::isUsingPointer() const {
    if (backend == nullptr) {
        return false;
    }

    const std::optional<std::uint64_t> finger = owner->getService<input::PointerEmulation>().getMouseFinger();
    return finger ? router.isUsingPointer(*finger) : router.isUsingPointer();
}

bool Ui::isUsingPointer(std::uint64_t touchId) const {
    return backend != nullptr && router.isUsingPointer(touchId);
}

bool Ui::isUsingWheel() const {
    return backend != nullptr && router.isUsingWheel();
}

// A surface that holds the keys uses them while its GUIs take them, as the screen does.
bool Ui::isUsingKeyboard() const {
    if (backend == nullptr) {
        return false;
    }

    return focusedSurface != nullptr ? focusedSurface->isUsingKeyboard() : router.isUsingKeyboard();
}

} // namespace haylen::ui
