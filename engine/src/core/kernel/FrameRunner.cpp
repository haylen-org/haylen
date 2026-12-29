#include "core/kernel/FrameRunner.hpp"

#include <algorithm>
#include <exception>
#include <span>
#include <utility>

#include "core/EngineState.hpp"
#include "haylen/debug/ProfileScope.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/scenes/ViewsClient.hpp"
#include "platform/EnginePlatform.hpp"

namespace haylen::core {

FrameRunner::FrameRunner(Engine& owner, EngineState& engineState) : engine(owner), state(engineState), redraw(engineState.config.window.redraw) {}

void FrameRunner::beginFrame(bool canDraw) noexcept {
    drawing = canDraw;
}

// An app that waited for its holds starts first, as a lifecycle step, so it hears the news of its first frame. Window changes, the events of the plugins of the process and the replies of the platform arrive before the app updates, and their callbacks may fail like any app code. The replies of the platform settle their promises before the event loop runs, so a coroutine that awaits a native call resumes in the frame its reply reaches, and whatever arrived asks an app that redraws on change for this frame.
void FrameRunner::runPlatformStage(double delta) {
    if (state.recovering) {
        engine.leaveErrorScreen();
    }

    if (state.applicationPending && !state.errorScreen && !state.startHolds.isHeld()) {
        const Engine::PhaseScope scope(engine, Engine::Phase::Lifecycle);
        engine.startApplication();
    }

    platform::EnginePlatform& platform = *state.platform;
    platform.publishWindowChanges();
    // The events that plugins of the process publish belong to the app of the window, so an embedded app never takes them.
    if (!state.embedded && state.kernel.deliver(state.events, [this](const std::exception& exception) { engine.reportError(exception); })) {
        requestRedraw();
    }

    const debug::ProfileScope scope(state.profiler, "platform");
    if (platform.pump()) {
        requestRedraw();
    }

    state.plugins->runStage(PluginScope::Stage::Platform, makeStageContext(delta, 0.0, nullptr));
}

// The input plugin takes the input of the player first in its stage, and the plugins hear it after.
void FrameRunner::runInputStage(double delta) {
    const debug::ProfileScope scope(state.profiler, "input");
    try {
        state.plugins->runStage(PluginScope::Stage::Input, makeStageContext(delta, 0.0, nullptr));
    } catch (const std::exception& exception) {
        engine.reportError(exception);
    }
}

void FrameRunner::runEventLoop(double frameSeconds) {
    const debug::ProfileScope scope(state.profiler, "scripts");
    const std::chrono::nanoseconds budget = getPollBudget(frameSeconds);
    const JobSystem::Poll polled = state.jobs->poll(budget);
    loopPoll = {.budget = budget, .ran = polled.ran, .pending = polled.pending, .idleMilliseconds = polled.idleMilliseconds};
}

// A frame that an app that redraws on change skips draws nothing and updates nothing, so the picture of the frame before stays on the screen, and it keeps its time out of the fixed steps, while the timers count it in the stage of the platform, so the frame after it neither jumps nor catches up. A change that a frame updated while the window system took no frame draws once it takes frames again.
bool FrameRunner::takeUpdate(bool taking) {
    if (taking && std::exchange(drawMissed, false)) {
        requestRedraw();
    }

    const bool updating = takeRedraw();
    drawMissed = drawMissed || (updating && !taking);
    drawing = drawing && updating;
    return updating;
}

// An app that redraws always needs every frame. The frame that a change or a request of a plugin needs starts the settle of the frames after it, and a frame without a change still draws while the settle lasts. The requests of the plugins are taken in every frame, so none of them outlasts the frame after it, and the compute programs that compile in the background go on in every frame too.
bool FrameRunner::takeRedraw() {
    const bool requested = state.frames.takeRequests();
    const bool compiling = state.graphics->advanceCompiles();
    if (redraw == platform::Window::Redraw::Always) {
        return true;
    }

    const bool needed = requested || compiling || isRedrawNeeded();
    redrawRequested = false;
    heardEvents = state.events.getHeardCount();
    if (needed) {
        settleFrames = Engine::kSettleFrames;
        return true;
    }

    if (settleFrames > 0) {
        --settleFrames;
        return true;
    }

    return false;
}

// The checks run from the cheapest.
bool FrameRunner::isRedrawNeeded() const {
    if (redrawRequested || loopPoll.ran || state.events.getHeardCount() != heardEvents) {
        return true;
    }

    if (!frameComplete || state.errorScreen || state.applicationPending) {
        return true;
    }

    return state.composer->isReadingScreen() || state.composer->isFollowingSimulations() || state.graphics->isCapturing() || state.graphics->getPendingReadCount() > 0 || state.graphics->getPendingCompressionCount() > 0;
}

// The fixed steps the clock owes run first, then the frame update of the plugins, where the timers fire and the tweens advance first and the scenes last, and then their late update.
void FrameRunner::updateApp(double delta) {
    debug::Profiler& profiler = state.profiler;
    const double step = state.clock.getFixedStep();
    while (state.clock.consumeFixedStep()) {
        const debug::ProfileScope scope(profiler, "fixedUpdate");
        state.plugins->runStage(PluginScope::Stage::FixedUpdate, makeStageContext(delta, step, nullptr));
    }

    const debug::ProfileScope scope(profiler, "update");

    state.plugins->runStage(PluginScope::Stage::Update, makeStageContext(delta, 0.0, nullptr));
    state.plugins->runStage(PluginScope::Stage::LateUpdate, makeStageContext(delta, 0.0, nullptr));
}

void FrameRunner::runPreUpdateStage(double delta) {
    state.plugins->runStage(PluginScope::Stage::PreUpdate, makeStageContext(delta, 0.0, nullptr));
}

HaylenStageContext FrameRunner::makeStageContext(double delta, double step, const HaylenScenesViewsView* view) const noexcept {
    return {.header = {}, .stage = 0, .frame = state.clock.getFrameIndex(), .delta = delta, .step = step, .view = view, .drawing = drawing};
}

void FrameRunner::drawFrame() {
    render();
    if (!state.composer->isWaiting()) {
        finishDrawing();
    }
}

void FrameRunner::render() {
    debug::Profiler& profiler = state.profiler;
    graphics::FrameComposer& composer = *state.composer;
    platform::EnginePlatform& platform = *state.platform;

    // Rendering records the entries of every renderer and the composer submits the whole frame at the end. A frame the app asked to read back renders into an image of the pixel size of the viewport, which then covers the screen.
    state.frames.beginDrawing();
    composer.beginFrame(engine.getService<graphics::Viewport>(), state.config.clearColor);

    try {
        const debug::ProfileScope scope(profiler, "render");
        if (composer.advanceSimulations()) {
            state.frames.markIncomplete();
        }

        if (!state.errorScreen) {
            renderViews();
        }
    } catch (const std::exception& exception) {
        engine.reportError(exception);
    }

    if (state.errorScreensService->isShowing()) {
        state.errorScreensService->render();
    } else if (state.errorScreen) {
        state.errorScreen->render();
    }

    platform.paintStatusBar();

    try {
        state.plugins->runStage(PluginScope::Stage::Overlay, makeStageContext(0.0, 0.0, nullptr));
    } catch (const std::exception& exception) {
        engine.reportError(exception);
    }

    platform.presentOutputs(composer);

    try {
        const debug::ProfileScope scope(profiler, "submit");
        composer.setWindowShown(platform.isWindowShown());
        composer.setFrameNumber(state.frames.getMarker().frame);
        composer.endFrame(platform.isFrameTransparent());
    } catch (const std::exception& exception) {
        engine.reportError(exception);
    }
}

// The steps of simulations that waited for their programs go on as they do in a frame that draws, and what an update of an app that nobody sees drew leaves with its frame.
void FrameRunner::submitWork() {
    graphics::FrameComposer& composer = *state.composer;
    if (composer.isHoldingWork()) {
        return;
    }

    try {
        const debug::ProfileScope scope(state.profiler, "submit");
        if (composer.isUnseen()) {
            composer.dropDraws();
        }

        static_cast<void>(composer.advanceSimulations());
        composer.submitWork();
    } catch (const std::exception& exception) {
        engine.reportError(exception);
    }

    if (!composer.isWaiting()) {
        finishWork();
    }
}

void FrameRunner::finishWork() {
    try {
        state.graphics->processReads(*state.jobs);
    } catch (const std::exception& exception) {
        engine.reportError(exception);
    }

    try {
        state.graphics->processPreparations();
    } catch (const std::exception& exception) {
        engine.reportError(exception);
    }
}

void FrameRunner::finishDrawing() {
    try {
        state.composer->processReads();
    } catch (const std::exception& exception) {
        engine.reportError(exception);
    }

    try {
        state.graphics->processPreparations();
    } catch (const std::exception& exception) {
        engine.reportError(exception);
    }

    runEndFrameStage();
    state.platform->markFrameDrawn();
    frameComplete = checkFrameComplete();
}

void FrameRunner::runEndFrameStage() {
    try {
        state.plugins->runStage(PluginScope::Stage::EndFrame, makeStageContext(0.0, 0.0, nullptr));
    } catch (const std::exception& exception) {
        engine.reportError(exception);
    }
}

// Each view of `haylen.scenes.Views` runs the drawing and then the interface of the plugins, which the provider opens and closes around them, so the views before the last one of a transition render into their own images. Without a provider the frame has one view, the current one.
void FrameRunner::renderViews() {
    state.plugins->runStage(PluginScope::Stage::PrepareRender, makeStageContext(0.0, 0.0, nullptr));

    const scenes::ViewsClient views = engine.findClient<scenes::ViewsClient>();
    if (!views.isPresent()) {
        state.plugins->runStage(PluginScope::Stage::Render, makeStageContext(0.0, 0.0, &kSingleView));
        state.plugins->runStage(PluginScope::Stage::Ui, makeStageContext(0.0, 0.0, &kSingleView));
        return;
    }

    const std::uint32_t count = views.getCount();
    for (std::uint32_t index = 0; index < count; ++index) {
        const HaylenScenesViewsView view = scenes::ViewsClient::View::toC(views.beginView(index));
        state.plugins->runStage(PluginScope::Stage::Render, makeStageContext(0.0, 0.0, &view));
        state.plugins->runStage(PluginScope::Stage::Ui, makeStageContext(0.0, 0.0, &view));
        views.endView(index);
    }
}

bool FrameRunner::checkFrameComplete() const {
    if (state.errorScreen || state.applicationPending) {
        return true;
    }

    return !state.frames.isIncomplete();
}

void FrameRunner::requestRedraw() noexcept {
    redrawRequested = true;
}

void FrameRunner::setRedraw(platform::Window::Redraw value) noexcept {
    redraw = value;
    requestRedraw();
}

platform::Window::Redraw FrameRunner::getRedraw() const noexcept {
    return redraw;
}

bool FrameRunner::isFrameComplete() const noexcept {
    return frameComplete;
}

bool FrameRunner::isDrawing() const noexcept {
    return drawing;
}

const Engine::EventLoopPoll& FrameRunner::getEventLoopPoll() const noexcept {
    return loopPoll;
}

std::chrono::nanoseconds FrameRunner::getPollBudget(double frameSeconds) noexcept {
    const std::chrono::duration<double> share(frameSeconds * kPollBudgetShare);
    return std::clamp(std::chrono::duration_cast<std::chrono::nanoseconds>(share), kMinimumPollBudget, kMaximumPollBudget);
}

} // namespace haylen::core
