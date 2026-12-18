#include "core/kernel/FrameRunner.hpp"

#include <algorithm>
#include <cstddef>
#include <exception>
#include <utility>

#include "core/EngineState.hpp"
#include "graphics/ViewportMapping.hpp"
#include "haylen/debug/ProfileScope.hpp"
#include "platform/BoundaryGuard.hpp"
#include "platform/EnginePlatform.hpp"

namespace haylen::core {

FrameRunner::FrameRunner(Engine& owner, EngineState& engineState) : engine(owner), state(engineState), redraw(engineState.config.window.redraw) {}

void FrameRunner::run(double frameSeconds) {
    platform::EnginePlatform& platform = *state.platform;

    // The failures of realtime entries, such as the callbacks of the audio device, reach the log from the frame, since their threads cannot allocate.
    platform::BoundaryGuard::reportRealtime();

    // Native UI that covered or uncovered the app since the last frame changes its state before the frame decides whether it is halted, and the screen that the app asked for reaches the platform once the cover holds.
    try {
        platform.beginFrame();
    } catch (const std::exception& exception) {
        engine.reportError(exception);
    }

    // A halted app lets no time pass, and an app in the background draws nothing, so it does no GPU work. A covered app draws one frame once the cover began, which shows it covered and stays on screen, and no more while the cover lasts, and an opaque screen of a plugin hides the app, which draws nothing under it. A window without area, such as a canvas that its page hides, shows nothing, so the app draws nothing and lays nothing out until it has an area again.
    const bool halted = platform.isHalted();
    const bool hidden = platform.isHidden();
    const bool taking = platform.isTakingFrames();
    drawing = platform.canDraw(state.viewportMapping->hasWindowArea());
    state.viewportMapping->remap();
    state.clock.advance(halted ? 0.0 : frameSeconds);
    const auto delta = static_cast<float>(state.clock.getDelta());

    debug::Profiler& profiler = state.profiler;
    profiler.beginFrame(frameSeconds);
    state.frames.beginFrame();
    state.lifecycleFailed = false;

    try {
        runPlatformStage(delta);
    } catch (const std::exception& exception) {
        engine.reportError(exception);
    }

    runInputStage(delta, halted, hidden);

    try {
        if (state.errorScreen) {
            state.errorScreen->update();
        }

        // Decoded assets create their GPU resources within the upload budget of the frame, so a burst of loads never stalls it, and before the event loop runs, so the promises they settle resume their coroutines in this frame. An app in the background creates none.
        if (!hidden && state.assets->finalizePending()) {
            requestRedraw();
        }

        runEventLoop(frameSeconds);

        // A frame that an app that redraws on change skips draws nothing and updates nothing, so the picture of the frame before stays on the screen, and it only lets the time of the timers pass and keeps its time out of the fixed steps, so the frame after it neither jumps nor catches up. A change that a frame updated while the window system took no frame draws once it takes frames again.
        if (taking && std::exchange(drawMissed, false)) {
            requestRedraw();
        }

        const bool updating = takeRedraw(halted);
        drawMissed = drawMissed || (updating && !taking);
        drawing = drawing && updating;

        if (!hidden) {
            state.plugins->runStage(PluginScope::Stage::PreUpdate, makeStageContext(delta, 0.0F, nullptr));
        }

        if (!state.errorScreen && !halted && updating) {
            updateApp(delta);
        } else if (!state.errorScreen && !halted) {
            state.clock.skipFixedSteps();
            state.timers.advance(state.clock);
        }

        state.audio->update(static_cast<float>(state.clock.getUnscaledDelta()));
        platform.followBackgroundPlayback();
    } catch (const std::exception& exception) {
        engine.reportError(exception);
    }

    if (drawing) {
        render();
        platform.markFrameDrawn();
        frameComplete = checkFrameComplete();
    }

    // Deferred signal slots and queued events run last, after everything the frame did, so what they change shows in the next frame.
    try {
        if (state.frameQueue.size() > 0) {
            requestRedraw();
        }

        state.frameQueue.flush();
    } catch (const std::exception& exception) {
        engine.reportError(exception);
    }

    state.graphics->collectGarbage();
    state.graphics->followSpareMemory(frameSeconds);
    state.input.endFrame();
    state.frames.endFrame(drawing);
    profiler.endFrame();
}

void FrameRunner::queueInput(const platform::Event& event) {
    queuedInput.push_back(event);
}

// An app that waited for its holds starts first, as a lifecycle step, so it hears the news of its first frame. Window changes, the events of the plugins of the process and the replies of the platform arrive before the app updates, and their callbacks may fail like any app code. The replies of the platform settle their promises before the event loop runs, so a coroutine that awaits a native call resumes in the frame its reply reaches, and whatever arrived asks an app that redraws on change for this frame.
void FrameRunner::runPlatformStage(float delta) {
    if (state.recovering) {
        engine.leaveErrorScreen();
    }

    if (state.applicationPending && !state.errorScreen && !state.startHolds.isHeld()) {
        const Engine::PhaseScope scope(engine, Engine::Phase::Lifecycle);
        engine.startApplication();
    }

    platform::EnginePlatform& platform = *state.platform;
    platform.publishWindowChanges();
    if (state.kernel.deliver(state.events)) {
        requestRedraw();
    }

    const debug::ProfileScope scope(state.profiler, "platform");
    if (platform.pump()) {
        requestRedraw();
    }

    state.tweens.setReducedMotion(platform.getAccessibility().getSettings().reducedMotion);
    state.plugins->runStage(PluginScope::Stage::Platform, makeStageContext(delta, 0.0F, nullptr));
}

// The input of the player reaches the listeners of the input and then the top scene in the order it arrived, and every input reaches them also when a listener of an earlier one failed. The gamepads, the action map and the gestures update after it, and the gamepads that connected or disconnected are announced, the ones of the start in the first frame.
void FrameRunner::runInputStage(float delta, bool halted, bool hidden) {
    const debug::ProfileScope scope(state.profiler, "input");
    std::swap(queuedInput, deliveredInput);
    for (const platform::Event& event : deliveredInput) {
        try {
            state.input.dispatch(event);
            if (!state.errorScreen) {
                state.scenes->event(event);
            }
        } catch (const std::exception& exception) {
            engine.reportError(exception);
        }
    }

    deliveredInput.clear();

    try {
        state.platform->getGamepadMotion().update(!hidden);
        state.host.pollGamepads(gamepads);
        state.input.updateGamepads(gamepads);
        if (!std::exchange(gamepadsPolled, true)) {
            state.input.hideHeldButtons();
        }

        state.actions.update(state.input, state.virtualInput, halted || state.scenes->isInputBlocked());
        state.input.updateTouchDurations(static_cast<float>(state.clock.getUnscaledDelta()));
        state.gestures.update(state.input, static_cast<float>(state.clock.getUnscaledDelta()));
        publishGamepadChanges();
        state.plugins->runStage(PluginScope::Stage::Input, makeStageContext(delta, 0.0F, nullptr));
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

// An app that redraws always needs every frame. The frame that a change or a request of a plugin needs starts the settle of the frames after it, and a frame without a change still draws while the settle lasts. The requests of the plugins are taken in every frame, so none of them outlasts the frame after it.
bool FrameRunner::takeRedraw(bool halted) {
    const bool requested = state.frames.takeRequests();
    if (redraw == platform::Window::Redraw::Always) {
        return true;
    }

    const bool needed = requested || isRedrawNeeded(halted);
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
bool FrameRunner::isRedrawNeeded(bool halted) const {
    if (redrawRequested || loopPoll.ran || state.events.getHeardCount() != heardEvents) {
        return true;
    }

    if (!frameComplete || state.errorScreen || state.applicationPending || state.input.isActive() || state.scenes->isTransitioning()) {
        return true;
    }

    if (state.composer->isReadingScreen() || state.graphics->isCapturing() || state.graphics->getPendingReadCount() > 0) {
        return true;
    }

    if (!halted && (state.timers.isDue(state.clock) || state.tweens.isAnimating(state.clock))) {
        return true;
    }

    return false;
}

// The fixed steps the clock owes run first, then the frame update of the timers, the tweens, the plugins and the scenes, and last the late update of the scenes and then of the plugins.
void FrameRunner::updateApp(float delta) {
    debug::Profiler& profiler = state.profiler;
    const auto step = static_cast<float>(state.clock.getFixedStep());
    while (state.clock.consumeFixedStep()) {
        const debug::ProfileScope scope(profiler, "fixedUpdate");
        state.actions.beginStep(step);
        state.scenes->fixedUpdate(state.clock);
        state.tweens.fixedUpdate(state.clock);

        state.plugins->runStage(PluginScope::Stage::FixedUpdate, makeStageContext(delta, step, nullptr));
    }

    const debug::ProfileScope scope(profiler, "update");
    state.timers.update(state.clock);
    state.tweens.update(state.clock);

    state.plugins->runStage(PluginScope::Stage::Update, makeStageContext(delta, 0.0F, nullptr));
    state.scenes->update(state.clock);
    state.scenes->lateUpdate(state.clock);
    state.plugins->runStage(PluginScope::Stage::LateUpdate, makeStageContext(delta, 0.0F, nullptr));
}

HaylenStageContext FrameRunner::makeStageContext(float delta, float step, const SceneView* view) const noexcept {
    return {.header = {}, .stage = 0, .frame = state.clock.getFrameIndex(), .delta = delta, .step = step, .view = view};
}

// Gamepads count from one in the event, as haylen.input counts them.
void FrameRunner::publishGamepadChanges() {
    for (std::size_t index = 0; index < gamepads.size(); ++index) {
        const input::GamepadState& gamepad = gamepads[index];
        std::optional<std::string>& known = gamepadNames[index];
        if (gamepad.connected == known.has_value()) {
            continue;
        }

        const int number = static_cast<int>(index) + 1;
        if (gamepad.connected) {
            known = gamepad.name;
            state.events.emit(Engine::GamepadConnected{.gamepad = number, .name = gamepad.name});
            continue;
        }

        const std::string name = std::move(*known);
        known.reset();
        state.events.emit(Engine::GamepadDisconnected{.gamepad = number, .name = name});
    }
}

void FrameRunner::render() {
    debug::Profiler& profiler = state.profiler;
    graphics::FrameComposer& composer = *state.composer;
    platform::EnginePlatform& platform = *state.platform;

    // Rendering records the entries of every renderer and the composer submits the whole frame at the end. A frame the app asked to read back renders into an image of the pixel size of the viewport, which then covers the screen.
    state.frames.beginDrawing();
    composer.beginFrame(state.viewport, state.config.clearColor);

    try {
        const debug::ProfileScope scope(profiler, "render");

        if (!state.errorScreen) {
            renderScenes();
        }
    } catch (const std::exception& exception) {
        engine.reportError(exception);
    }

    if (state.errorScreen) {
        state.errorScreen->render();
    }

    platform.paintStatusBar();

    try {
        state.plugins->runStage(PluginScope::Stage::Overlay, makeStageContext(0.0F, 0.0F, nullptr));
    } catch (const std::exception& exception) {
        engine.reportError(exception);
    }

    platform.presentOutputs(composer);

    try {
        const debug::ProfileScope scope(profiler, "submit");
        composer.setWindowShown(platform.isWindowShown());
        composer.endFrame(platform.isFrameTransparent());
    } catch (const std::exception& exception) {
        engine.reportError(exception);
    }

    try {
        composer.processReads();
    } catch (const std::exception& exception) {
        engine.reportError(exception);
    }

    try {
        state.graphics->processPreparations();
    } catch (const std::exception& exception) {
        engine.reportError(exception);
    }

    try {
        state.plugins->runStage(PluginScope::Stage::EndFrame, makeStageContext(0.0F, 0.0F, nullptr));
    } catch (const std::exception& exception) {
        engine.reportError(exception);
    }
}

// Each view renders its scenes, with the drawing of the plugins in the current view and the interface of the plugins in every view. During a transition the views before the last one go into their own images, and the last one draws the effect on the screen before its own scenes.
void FrameRunner::renderScenes() {
    graphics::FrameComposer& composer = *state.composer;
    SceneManager& scenes = *state.scenes;
    scenes.prepareViews();
    state.plugins->runStage(PluginScope::Stage::PrepareRender, makeStageContext(0.0F, 0.0F, nullptr));

    for (const SceneView& view : scenes.getViews()) {
        if (view.target.isValid()) {
            composer.beginCapture(view.target, state.config.clearColor);
        }

        if (view.effect) {
            scenes.renderTransition(view);
        }

        scenes.render(view);

        if (view.current) {
            state.plugins->runStage(PluginScope::Stage::Render, makeStageContext(0.0F, 0.0F, &view));
        }

        scenes.ui(view);
        state.plugins->runStage(PluginScope::Stage::Ui, makeStageContext(0.0F, 0.0F, &view));

        if (view.target.isValid()) {
            composer.endCapture();
        }
    }
}

// The first scene that loads without a loading view leaves the screen to the clear color until it enters.
bool FrameRunner::checkFrameComplete() const {
    if (state.errorScreen || state.applicationPending) {
        return true;
    }

    const SceneManager& scenes = *state.scenes;
    if (scenes.empty() && scenes.isTransitioning() && !scenes.isLoadingViewShown()) {
        return false;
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
