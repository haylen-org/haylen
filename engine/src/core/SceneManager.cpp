#include "haylen/core/SceneManager.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <exception>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/NameSuccession.hpp"
#include "haylen/core/BuiltInName.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/TweenManager.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/ScreenCanvas.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "haylen/platform/Accessibility.hpp"

namespace haylen::core {

SceneManager::~SceneManager() = default;

void SceneManager::push(std::shared_ptr<Scene> scene) {
    push(std::move(scene), Options{});
}

void SceneManager::push(std::shared_ptr<Scene> scene, Options options) {
    if (!scene) {
        throw std::invalid_argument("Cannot push an empty scene.");
    }

    request({.operation = Operation::Push, .scene = std::move(scene), .options = std::move(options)});
}

void SceneManager::replace(std::shared_ptr<Scene> scene) {
    replace(std::move(scene), Options{});
}

void SceneManager::replace(std::shared_ptr<Scene> scene, Options options) {
    if (!scene) {
        throw std::invalid_argument("Cannot replace with an empty scene.");
    }

    request({.operation = Operation::Replace, .scene = std::move(scene), .options = std::move(options)});
}

void SceneManager::pop() {
    pop(Transition{});
}

void SceneManager::pop(Transition transition, Completion completion, Lifetime owner) {
    request({.operation = Operation::Pop, .options = {.transition = std::move(transition), .completion = std::move(completion), .owner = std::move(owner)}});
}

void SceneManager::popTo(std::size_t level) {
    popTo(level, Transition{});
}

void SceneManager::popTo(std::size_t level, Transition transition, Completion completion, Lifetime owner) {
    request({.operation = Operation::PopTo, .level = level, .options = {.transition = std::move(transition), .completion = std::move(completion), .owner = std::move(owner)}});
}

void SceneManager::popToRoot() {
    popTo(1, Transition{});
}

void SceneManager::popToRoot(Transition transition, Completion completion, Lifetime owner) {
    popTo(1, std::move(transition), std::move(completion), std::move(owner));
}

void SceneManager::request(Change change) {
    if (closed) {
        throw std::logic_error("The app stopped, so it changes no more scenes.");
    }

    const Options& options = change.options;
    if (options.transition.duration > 0.0F && !options.transition.effect) {
        throw std::invalid_argument("A scene transition with a duration needs an effect.");
    }

    if (options.loadingDelay < 0.0F || options.minLoadingTime < 0.0F || options.loadingFadeOut < 0.0F) {
        throw std::invalid_argument("The loading delay, the minimum loading time and the loading fade-out cannot be negative.");
    }

    // The completion of an owner that ended never runs, whatever ends the change.
    change.options.completion = change.options.owner.guard(std::move(change.options.completion));

    if (scopeDepth > 0) {
        if (isRepeated(change)) {
            drop(std::move(change));
            return;
        }

        change.asker = getTopShared();
        change.scope = scopes;
    }

    auto shared = std::make_shared<Change>(std::move(change));
    if (pending) {
        queue.push_back(std::move(shared));
        return;
    }

    pending = std::move(shared);
}

// A scene leaves once, so what its later frames ask for counts no more, while one frame may ask for several changes in a row, such as a pop and a push.
bool SceneManager::isRepeated(const Change& change) const {
    const std::shared_ptr<Scene> asker = getTopShared();
    if (!asker) {
        return false;
    }

    bool repeated = false;
    bool follows = false;
    std::vector<std::shared_ptr<Change>> asked(queue.begin(), queue.end());
    if (pending) {
        asked.push_back(pending);
    }

    for (const std::shared_ptr<Change>& earlier : asked) {
        if (earlier->asker.lock() != asker) {
            continue;
        }

        if (change.operation == Operation::Replace && earlier->operation == Operation::Replace) {
            return true;
        }

        follows = follows || earlier->scope == scopes;
        repeated = repeated || earlier->operation != Operation::Push || change.operation == Operation::Push;
    }

    return repeated && !follows;
}

void SceneManager::drop(Change change) {
    const std::shared_ptr<Scene> asker = getTopShared();
    if (reported.lock() != asker) {
        reported = asker;
        Log::warning("A scene asked for a change of the scenes again while the change that it asked for before still waits or plays, so only the first one counts. Ask for it once, or only while \"scene.transitioning()\" is false.");
    }

    if (change.options.completion) {
        engine->getJobs().postToFrame([completion = std::move(change.options.completion)] { completion({.outcome = scenes::Outcome::Dropped}); });
    }
}

void SceneManager::preload(std::shared_ptr<Scene> scene, Variant parameters, Completion completion, Lifetime owner) {
    if (!scene) {
        throw std::invalid_argument("Cannot preload an empty scene.");
    }

    if (!needsLoad(scene.get())) {
        throw std::invalid_argument("The scene is already loaded or on the stack.");
    }

    if (closed) {
        throw std::logic_error("The app stopped, so it loads no more scenes.");
    }

    preloaded.push_back(scene);

    if (completion) {
        watchers.emplace_back(scene, owner.guard(std::move(completion)));
    }

    startLoad(scene, std::move(parameters));
}

void SceneManager::cancelPreload(const Scene& scene) {
    const auto found = std::ranges::find_if(preloaded, [&scene](const std::shared_ptr<Scene>& candidate) { return candidate.get() == &scene; });
    if (found == preloaded.end()) {
        throw std::invalid_argument("The scene is not preloaded.");
    }

    const std::shared_ptr<Scene> cancelled = *found;
    preloaded.erase(found);
    unloadNotifying(cancelled, {.outcome = scenes::Outcome::Dropped});
}

bool SceneManager::isPreloaded(const Scene& scene) const {
    return std::ranges::any_of(preloaded, [&scene](const std::shared_ptr<Scene>& candidate) { return candidate.get() == &scene; });
}

// The views of the last frame still hold their scenes, which must go while the plugins that made them still run, also when a scene fails to leave.
void SceneManager::close() {
    closed = true;
    FailureList failures;
    failures.attempt([this] { clear(); });
    views.clear();
    openedView.reset();
    plainView.scenes.clear();
    failures.raise();
}

void SceneManager::clear() {
    // Every scene leaves and every completion runs even when one of them fails, and the first failure is reported at the end.
    FailureList failures;
    // clang-format off
    const auto attempt = [&failures](const auto& step) {
        try {
            step();
        } catch (...) {
            failures.add(std::current_exception());
        }
    };
    // clang-format on

    // The pending change stays pending while the scenes leave, so changes that their hooks request queue behind it and are dropped with it.
    if (pending && pending->viewShown) {
        attempt([this] { hideLoadingView(*pending); });
    }

    while (!stack.empty()) {
        const std::shared_ptr<Scene> scene = stack.back();
        stack.pop_back();
        attempt([this, &scene] { retire(scene); });
    }

    for (const std::shared_ptr<Scene>& scene : std::exchange(leaving, {})) {
        attempt([this, &scene] { retire(scene); });
    }

    // The next scene of the pending change and the preloaded scenes unload without entering, each one once, since a change takes its preloaded scene out of the list only as it starts.
    std::vector<std::shared_ptr<Scene>> loaded = std::exchange(preloaded, {});
    if (pending && pending->phase != Phase::Start && pending->scene && (pending->scene->state == Scene::State::Loading || pending->scene->state == Scene::State::Loaded)) {
        loaded.push_back(pending->scene);
    }

    for (const std::shared_ptr<Scene>& scene : loaded) {
        attempt([this, &scene] { unloadScene(scene); });
    }

    std::vector<std::shared_ptr<Change>> dropped(std::make_move_iterator(queue.begin()), std::make_move_iterator(queue.end()));
    queue.clear();

    if (pending) {
        dropped.insert(dropped.begin(), std::exchange(pending, {}));
    }

    endTransition();

    for (const auto& [scene, completion] : std::exchange(watchers, {})) {
        attempt([&completion] { completion({.outcome = scenes::Outcome::Dropped}); });
    }

    for (const std::shared_ptr<Change>& change : dropped) {
        if (change->options.completion) {
            attempt([&change] { change->options.completion({.outcome = scenes::Outcome::Dropped}); });
        }
    }

    failures.raise();
}

Scene* SceneManager::getTop() const noexcept {
    return stack.empty() ? nullptr : stack.back().get();
}

std::shared_ptr<Scene> SceneManager::getTopShared() const noexcept {
    return stack.empty() ? nullptr : stack.back();
}

Scene& SceneManager::at(std::size_t index) const {
    if (index >= stack.size()) {
        throw std::out_of_range("The scene stack has no scene at that index.");
    }

    return *stack[index];
}

std::optional<std::size_t> SceneManager::find(const Scene& scene) const noexcept {
    const auto found = std::find_if(stack.begin(), stack.end(), [&scene](const std::shared_ptr<Scene>& candidate) { return candidate.get() == &scene; });
    if (found == stack.end()) {
        return std::nullopt;
    }

    return static_cast<std::size_t>(found - stack.begin());
}

ProcessMode SceneManager::getProcessMode(std::size_t index) const {
    for (std::size_t level = std::min(index + 1, stack.size()); level > 0; --level) {
        const ProcessMode mode = stack[level - 1]->getProcessMode();
        if (mode != ProcessMode::Inherit) {
            return mode;
        }
    }

    return ProcessMode::Pausable;
}

void SceneManager::notifyPauseChange(bool gamePaused) {
    // The hooks may change the stack, so the scenes to tell are found first and each one is told only while it is still on the stack.
    std::vector<std::pair<std::shared_ptr<Scene>, bool>> changed;
    for (std::size_t index = 0; index < stack.size(); ++index) {
        const ProcessMode mode = getProcessMode(index);
        const bool running = FrameClock::canProcess(mode, gamePaused);
        if (running != FrameClock::canProcess(mode, !gamePaused)) {
            changed.emplace_back(stack[index], running);
        }
    }

    for (const auto& [scene, running] : changed) {
        if (!find(*scene)) {
            continue;
        }

        if (running) {
            scene->unpaused(*engine);
        } else {
            scene->paused(*engine);
        }
    }
}

bool SceneManager::isTakingInput(const Scene& scene) const {
    return getTop() == &scene && !isInputBlocked() && canProcessTop(engine->getClock()) && engine->getError() == nullptr;
}

// A covered scene waits under the scenes on top of it, so only a top scene that is not covered runs.
bool SceneManager::canProcessTop(const FrameClock& clock) const {
    return !stack.empty() && stack.back()->state != Scene::State::Covered && clock.canProcess(getProcessMode(stack.size() - 1));
}

bool SceneManager::needsLoad(const Scene* scene) noexcept {
    return scene != nullptr && (scene->state == Scene::State::Created || scene->state == Scene::State::Unloaded);
}

void SceneManager::startLoad(const std::shared_ptr<Scene>& scene, Variant parameters) {
    auto load = std::make_shared<SceneLoad>(*engine, std::move(parameters));
    scene->state = Scene::State::Loading;
    scene->loading = load;
    if (nodes::NodesPlugin* nodes = engine->findService<nodes::NodesPlugin>()) {
        scene->world = nodes->createWorld();
    }

    publish<SceneLoading>(*scene);

    if (scene->loading != load) {
        return;
    }

    // A hook that throws fails the load like a failed deferral, and the load settles at once when the hook finished it. The failure is caught inside the phase, so a load whose failure the app handles leaves no lifecycle failure behind.
    {
        const Engine::PhaseScope scope(*engine, Engine::Phase::Lifecycle);
        try {
            scene->load(*engine, *load);
        } catch (const core::AppError& error) {
            load->fail(error);
        } catch (const std::exception& exception) {
            load->fail(core::AppError(ExceptionText::describe(exception)));
        }
    }

    load->release();

    if (scene->loading == load) {
        settle(scene);
    }
}

void SceneManager::settle(const std::shared_ptr<Scene>& scene) {
    const std::shared_ptr<SceneLoad> load = scene->loading;
    if (scene->state != Scene::State::Loading || !load || !(load->isFinished() || load->getError())) {
        return;
    }

    if (load->isFinished()) {
        scene->state = Scene::State::Loaded;
        publish<SceneLoaded>(*scene);
        notifyWatchers(*scene, {});
        return;
    }

    // A listener may clear the stack or cancel the preload, which already unloaded the scene.
    const core::AppError error = *load->getError();
    const bool taken = engine->getEvents().emit(SceneLoadFailed{.scene = scene.get(), .error = &error});

    if (scene->loading != load) {
        return;
    }

    std::erase(preloaded, scene);

    if (pending && pending->scene == scene && pending->phase != Phase::Start) {
        pending->failure = error;
        pending->failureTaken = taken;
    }

    unloadNotifying(scene, {.outcome = scenes::Outcome::Failed, .error = error});
}

// The preloads that wait for the scene settle even when its unload hook fails, whose error is raised once they did.
void SceneManager::unloadNotifying(const std::shared_ptr<Scene>& scene, const Result& result) {
    std::exception_ptr failure;
    try {
        unloadScene(scene);
    } catch (...) {
        failure = std::current_exception();
    }

    notifyWatchers(*scene, result);

    if (failure) {
        std::rethrow_exception(failure);
    }
}

// Settling runs the listeners of the load events, which may change which scenes load, so the loading scenes are taken first.
void SceneManager::settleLoads() {
    std::vector<std::shared_ptr<Scene>> loading = preloaded;
    if (pending && pending->scene && pending->phase != Phase::Start) {
        loading.push_back(pending->scene);
    }

    for (const std::shared_ptr<Scene>& scene : loading) {
        settle(scene);
    }
}

void SceneManager::notifyWatchers(const Scene& scene, const Result& result) {
    std::vector<Completion> matched;
    for (auto entry = watchers.begin(); entry != watchers.end();) {
        if (entry->first.get() != &scene) {
            ++entry;
            continue;
        }

        matched.push_back(std::move(entry->second));
        entry = watchers.erase(entry);
    }

    for (const Completion& completion : matched) {
        completion(result);
    }
}

template <typename Published> void SceneManager::publish(const Scene& scene) {
    static_cast<void>(engine->getEvents().emit(Published{.scene = &scene}));
}

template <typename Published> void SceneManager::publishPhase(const Change& change) {
    static_cast<void>(engine->getEvents().emit(Published{.from = change.from.get(), .to = findPhaseTarget(change)}));
}

// The events of the out phase carry the scene the change brings on top, and the events of the in phase the scene on top once the change applied or restored the stack.
const Scene* SceneManager::findPhaseTarget(const Change& change) const {
    if (change.phase == Phase::In || (!change.scene && change.phase == Phase::Covered)) {
        return getTop();
    }

    if (!change.scene) {
        const std::size_t keep = getKeptLevel(change);
        return keep > 0 ? stack[keep - 1].get() : nullptr;
    }

    return change.scene.get();
}

void SceneManager::addEvents(TypeRegistry& types) {
    types.add<Scene>();
    types.add<SceneLoading>();
    types.add<SceneLoaded>();
    types.add<SceneLoadFailed>();
    types.add<SceneEntered>();
    types.add<SceneExited>();
    types.add<SceneUnloaded>();
    types.add<SceneCovered>();
    types.add<SceneUncovered>();
    types.add<SceneExitTransitionStarted>();
    types.add<SceneEnterTransitionFinished>();
    types.add<TransitionOutStarted>();
    types.add<TransitionOutFinished>();
    types.add<TransitionInStarted>();
    types.add<TransitionInFinished>();
}

std::size_t SceneManager::getKeptLevel(const Change& change) const noexcept {
    switch (change.operation) {
    case Operation::Push:
        return stack.size();
    case Operation::Replace:
    case Operation::Pop:
        return stack.empty() ? 0 : stack.size() - 1;
    case Operation::PopTo:
        return std::min(change.level, stack.size());
    }

    return stack.size();
}

void SceneManager::update(const FrameClock& clock) {
    const auto delta = static_cast<float>(clock.getUnscaledDelta());
    settleLoads();
    advance(delta);
    letGoOfUnloaded();

    if (isLoadingViewShown()) {
        const std::shared_ptr<Change> change = pending;
        change->options.loading->update(*engine, delta, getLoadingProgress(*change));
    }

    if (canProcessTop(clock)) {
        const FrameScope scope(*this);
        getTopShared()->update(*engine, static_cast<float>(clock.getDelta()));
    }
}

void SceneManager::lateUpdate(const FrameClock& clock) {
    if (canProcessTop(clock)) {
        const FrameScope scope(*this);
        getTopShared()->lateUpdate(*engine, static_cast<float>(clock.getDelta()));
    }
}

// The frame that starts a motion of a change also runs the hooks of its scenes, which may build a whole level, so neither that frame nor its time in the next update counts and the motion shows from its start. A change whose hook or listener fails ends there, with the stack as the failure left it, so once the app recovers from the error no step runs twice, such as a pop that would pop one scene more.
void SceneManager::advance(float deltaSeconds) {
    float remaining = pending && std::exchange(pending->fresh, false) ? 0.0F : deltaSeconds;
    while (pending) {
        const std::shared_ptr<Change> change = pending;
        try {
            if (!step(change, remaining)) {
                return;
            }

            if (change->fresh) {
                remaining = 0.0F;
            }
        } catch (const std::exception& exception) {
            if (pending == change) {
                takeNext();
                abandon(*change);

                if (change->options.completion) {
                    const auto* error = dynamic_cast<const core::AppError*>(&exception);
                    change->options.completion({.outcome = scenes::Outcome::Failed, .error = error != nullptr ? *error : core::AppError(ExceptionText::describe(exception))});
                }
            }

            throw;
        }
    }
}

// A change that failed lets go of what only it holds: its loading view, the scenes that waited to exit through its effect and the next scene that never entered. The app hears the failure of the change, so a step that fails here too reaches the log.
void SceneManager::abandon(Change& change) {
    FailureList failures;
    if (change.viewShown) {
        failures.attempt([this, &change] { hideLoadingView(change); });
    }

    failures.attempt([this] { exitLeaving(); });

    const std::shared_ptr<Scene>& next = change.scene;
    const bool waiting = next && (next->state == Scene::State::Loading || next->state == Scene::State::Loaded);
    if (waiting && !isPreloaded(*next)) {
        failures.attempt([this, &next] { unloadNotifying(next, {.outcome = scenes::Outcome::Dropped}); });
    }

    for (const std::exception_ptr& failure : failures.take()) {
        try {
            std::rethrow_exception(failure);
        } catch (const std::exception& exception) {
            Log::error("A scene failed as well while the failed change of scenes let go of it: {}", ExceptionText::describe(exception));
        }
    }
}

// Hooks and listeners may clear the stack or request other changes, so every step checks that its change is still the pending one after it runs them. The time of an update goes to the effect unless the change spent it waiting for its load. Returns false while the change waits for its load or its effect.
bool SceneManager::step(const std::shared_ptr<Change>& change, float& remaining) {
    switch (change->phase) {
    case Phase::Start:
        start(change);
        return true;
    case Phase::Load:
        return stepLoad(change, remaining);
    case Phase::Out:
        return stepOut(change, remaining);
    case Phase::Covered:
        return stepCovered(change, remaining);
    case Phase::In:
        return stepIn(change, remaining);
    }

    return true;
}

// The load of a change without an effect that covers the screen ends with the switch of the scenes, or with the failure of the load.
bool SceneManager::stepLoad(const std::shared_ptr<Change>& change, float& remaining) {
    if (!waitForLoad(change, remaining)) {
        return false;
    }

    if (change->blocked) {
        remaining = 0.0F;
    }

    if (pending != change) {
        return true;
    }

    if (!change->failure) {
        switchScenes(change);
        return true;
    }

    takeNext();
    reportFailure(*change, change->from != nullptr);

    if (change->options.completion) {
        change->options.completion({.outcome = scenes::Outcome::Failed, .error = change->failure});
    }

    return true;
}

bool SceneManager::stepOut(const std::shared_ptr<Change>& change, float& remaining) {
    change->elapsed += std::exchange(remaining, 0.0F);
    if (!isFinished(*change) && getProgress(*change) < change->options.transition.effect->getSwitchProgress()) {
        return false;
    }

    coverScreen(change);
    return true;
}

// The covered screen waits for the load and then reveals the next scene, or the scenes on the stack again when the load failed.
bool SceneManager::stepCovered(const std::shared_ptr<Change>& change, float& remaining) {
    if (!waitForLoad(change, remaining)) {
        return false;
    }

    if (change->blocked) {
        remaining = 0.0F;
    }

    if (pending != change) {
        return true;
    }

    if (change->failure) {
        restoreScenes(change);
    } else {
        revealScene(change);
    }

    return true;
}

// The scenes that leave exit once the effect passes its exit point, and the change finishes with the effect.
bool SceneManager::stepIn(const std::shared_ptr<Change>& change, float& remaining) {
    change->elapsed += std::exchange(remaining, 0.0F);
    if (!change->exited && (isFinished(*change) || getProgress(*change) >= change->options.transition.effect->getExitProgress())) {
        change->exited = true;
        exitLeaving();

        if (pending == change && !change->outFinished) {
            change->outFinished = true;
            publishPhase<TransitionOutFinished>(*change);
        }

        return true;
    }

    if (!isFinished(*change)) {
        return false;
    }

    finish(change);
    return true;
}

// A transition that skips under reduced motion switches at once without its effect, and one that shortens plays in a quarter of its time.
void SceneManager::reduceMotion(Transition& transition) const {
    if (!engine->getAccessibility().getSettings().reducedMotion) {
        return;
    }

    if (transition.motionReduction == MotionReduction::Skip) {
        transition.duration = 0.0F;
        transition.effect.reset();
    } else if (transition.motionReduction == MotionReduction::Shorten) {
        transition.duration /= kShortenedSpeed;
    }
}

void SceneManager::start(const std::shared_ptr<Change>& change) {
    change->from = getTopShared();
    const std::shared_ptr<Scene>& scene = change->scene;
    if (scene && (find(*scene) || std::ranges::find(leaving, scene) != leaving.end())) {
        throw core::AppError("The scene is already on the stack.");
    }

    if (const auto taken = std::ranges::find(preloaded, scene); scene && taken != preloaded.end()) {
        if (!change->options.parameters.isNil()) {
            throw core::AppError("A preloaded scene keeps the \"parameters\" of its preload.");
        }

        preloaded.erase(taken);
    }

    // A pop that leaves the stack as it is ends at once.
    const std::size_t keep = getKeptLevel(*change);
    if (!scene && keep == stack.size()) {
        takeNext();

        if (change->options.completion) {
            change->options.completion({});
        }

        return;
    }

    reduceMotion(change->options.transition);
    const TransitionEffect* effect = change->options.transition.effect.get();
    change->covering = effect != nullptr && effect->getSwitchProgress() > 0.0F;
    if (!change->covering) {
        change->phase = Phase::Load;
        if (needsLoad(scene.get())) {
            startLoad(scene, std::move(change->options.parameters));
        }

        return;
    }

    // The scenes that leave the stack start exiting, the top scene hears that the transition takes it off the screen, and the next scene loads during the out phase unless the replaced scene unloads first.
    prepareImages(*effect);
    change->phase = Phase::Out;
    change->fresh = true;

    for (std::size_t level = keep; level < stack.size(); ++level) {
        stack[level]->state = Scene::State::Exiting;
    }

    if (change->from) {
        change->from->exitTransitionStarted(*engine);

        if (pending != change) {
            return;
        }

        publish<SceneExitTransitionStarted>(*change->from);

        if (pending != change) {
            return;
        }
    }

    publishPhase<TransitionOutStarted>(*change);
    const bool unloadFirst = change->operation == Operation::Replace && change->options.unloadBeforeLoad && change->from;
    if (pending == change && !unloadFirst && needsLoad(scene.get())) {
        startLoad(scene, std::move(change->options.parameters));
    }
}

bool SceneManager::waitForLoad(const std::shared_ptr<Change>& change, float deltaSeconds) {
    const bool loaded = change->failure || !change->scene || change->scene->state == Scene::State::Loaded;

    if (change->viewShown) {
        change->shown += deltaSeconds;
    }

    if (change->fading) {
        change->faded += deltaSeconds;
    }

    if (!loaded) {
        change->waited += deltaSeconds;
        change->blocked = true;
        if (change->options.loading && !change->viewShown && change->waited >= change->options.loadingDelay) {
            showLoadingView(change);
        }

        return false;
    }

    // A view that appeared stays for its minimum time and then fades out into the covered frame, unless the load failed.
    if (change->viewShown && !change->failure) {
        if (change->shown < change->options.minLoadingTime) {
            change->blocked = true;
            return false;
        }

        if (change->phase == Phase::Covered && change->faded < change->options.loadingFadeOut) {
            change->fresh = !change->fading;
            change->fading = true;
            change->blocked = true;
            return false;
        }
    }

    if (change->viewShown) {
        hideLoadingView(*change);
    }

    return true;
}

void SceneManager::showLoadingView(const std::shared_ptr<Change>& change) {
    change->viewShown = true;
    change->shown = 0.0F;
    const Engine::PhaseScope scope(*engine, Engine::Phase::Lifecycle);
    change->options.loading->enter(*engine);
}

void SceneManager::hideLoadingView(Change& change) {
    change.viewShown = false;
    change.fading = false;
    const Engine::PhaseScope scope(*engine, Engine::Phase::Lifecycle);
    change.options.loading->exit(*engine);
}

float SceneManager::getLoadingViewOpacity() const noexcept {
    if (!isLoadingViewShown()) {
        return 0.0F;
    }

    if (!pending->fading) {
        return 1.0F;
    }

    return std::clamp(1.0F - pending->faded / pending->options.loadingFadeOut, 0.0F, 1.0F);
}

SceneLoad::Progress SceneManager::getLoadingProgress(const Change& change) {
    return change.scene ? change.scene->getLoadProgress() : SceneLoad::Progress{.value = 1.0F};
}

// At full cover the stack changes: a pushed-over scene is covered, a replaced scene exits and unloads before the next scene loads or waits in the leaving list, and popped scenes exit and unload while the scene below them resumes.
void SceneManager::coverScreen(const std::shared_ptr<Change>& change) {
    change->outFinished = true;
    publishPhase<TransitionOutFinished>(*change);

    if (pending != change) {
        return;
    }

    // A load that already failed changes nothing, and the covered screen shows the scenes on the stack again.
    if (change->failure) {
        change->phase = Phase::Covered;
        return;
    }

    const std::size_t keep = getKeptLevel(*change);
    switch (change->operation) {
    case Operation::Push:
        if (change->from) {
            coverScene(change->from);
        }

        break;
    case Operation::Replace:
        if (change->from) {
            stack.pop_back();
            release(change->from, change->options.unloadBeforeLoad);
            letGoOfUnloaded();
        }

        if (pending == change && needsLoad(change->scene.get())) {
            startLoad(change->scene, std::move(change->options.parameters));
        }

        break;
    case Operation::Pop:
    case Operation::PopTo:
        while (stack.size() > keep && pending == change) {
            const std::shared_ptr<Scene> popped = stack.back();
            stack.pop_back();
            release(popped, true);
        }

        if (const std::shared_ptr<Scene> top = getTopShared(); top && pending == change) {
            uncoverScene(top);
        }

        break;
    }

    if (pending != change) {
        return;
    }

    change->phase = Phase::Covered;
}

void SceneManager::revealScene(const std::shared_ptr<Change>& change) {
    exitLeaving();

    if (pending != change) {
        return;
    }

    if (change->scene) {
        enterScene(change->scene);

        if (pending != change) {
            return;
        }
    }

    change->phase = Phase::In;
    change->fresh = true;
    publishPhase<TransitionInStarted>(*change);
}

// The scene that was on top comes back when it is still alive, whether the out phase covered it, left it waiting to exit or never reached it, and otherwise the scene below the replaced one does.
void SceneManager::restoreScenes(const std::shared_ptr<Change>& change) {
    const std::shared_ptr<Scene>& from = change->from;
    const bool waiting = from && std::ranges::find(leaving, from) != leaving.end();
    const bool kept = waiting || (from && find(*from));

    if (waiting) {
        std::erase(leaving, from);
        stack.push_back(from);
    }

    if (const std::shared_ptr<Scene> top = getTopShared(); top && top->state == Scene::State::Covered) {
        uncoverScene(top);
    } else if (top) {
        top->state = Scene::State::Entering;
    }

    if (pending != change) {
        return;
    }

    reportFailure(*change, kept);

    if (pending != change) {
        return;
    }

    change->phase = Phase::In;
    change->fresh = true;
    publishPhase<TransitionInStarted>(*change);
}

// Without an effect the stack changes at once, and an effect that shows both scenes starts with the outgoing scenes alive in the outgoing image until its exit point.
void SceneManager::switchScenes(const std::shared_ptr<Change>& change) {
    const TransitionEffect* effect = change->options.transition.effect.get();
    if (effect != nullptr) {
        prepareImages(*effect);
        copyVisible(outgoing);
        change->exited = false;
    }

    if (change->from) {
        change->from->exitTransitionStarted(*engine);

        if (pending != change) {
            return;
        }

        publish<SceneExitTransitionStarted>(*change->from);

        if (pending != change) {
            return;
        }
    }

    const bool exitNow = effect == nullptr;
    const std::size_t keep = getKeptLevel(*change);
    switch (change->operation) {
    case Operation::Push:
        if (change->from) {
            coverScene(change->from);
        }

        break;
    case Operation::Replace:
        if (change->from) {
            stack.pop_back();
            release(change->from, exitNow);
        }

        break;
    case Operation::Pop:
    case Operation::PopTo:
        while (stack.size() > keep && pending == change) {
            const std::shared_ptr<Scene> popped = stack.back();
            stack.pop_back();
            release(popped, exitNow);
        }

        if (const std::shared_ptr<Scene> top = getTopShared(); top && pending == change) {
            uncoverScene(top);
        }

        break;
    }

    if (pending != change) {
        return;
    }

    if (change->scene) {
        enterScene(change->scene);

        if (pending != change) {
            return;
        }
    }

    if (effect == nullptr) {
        finish(change);
        return;
    }

    // An effect that shows both scenes hides the current scenes while it shows the next ones, so both halves start together.
    change->phase = Phase::In;
    change->fresh = true;
    publishPhase<TransitionOutStarted>(*change);

    if (pending != change) {
        return;
    }

    publishPhase<TransitionInStarted>(*change);
}

void SceneManager::finish(const std::shared_ptr<Change>& change) {
    if (change->options.transition.effect) {
        publishPhase<TransitionInFinished>(*change);

        if (pending != change) {
            return;
        }
    }

    // The next change is already pending when the hooks run, so changes they request queue behind it.
    takeNext();
    FailureList failures;
    if (const std::shared_ptr<Scene> top = getTopShared(); top && top->state == Scene::State::Entering) {
        top->state = Scene::State::Active;
        // clang-format off
        failures.attempt([this, &top] {
            top->enterTransitionFinished(*engine);
            publish<SceneEnterTransitionFinished>(*top);
        });
        // clang-format on
    }

    // The change is done, so whoever waits for it hears that even when the last hook fails.
    if (change->options.completion) {
        failures.attempt([&change] { change->options.completion(change->failure ? Result{.outcome = scenes::Outcome::Failed, .error = change->failure} : Result{}); });
    }

    failures.raise();
}

void SceneManager::takeNext() noexcept {
    endTransition();
    pending.reset();

    if (!queue.empty()) {
        pending = std::move(queue.front());
        queue.pop_front();
    }
}

// A listener that consumed the event of the failed load takes the failure. Otherwise the log reports it while a scene the change kept stays on screen, and the error screen shows it when no such scene is left.
void SceneManager::reportFailure(const Change& change, bool currentKept) {
    if (change.failureTaken) {
        return;
    }

    const core::AppError& error = *change.failure;

    if (currentKept) {
        Log::error("A scene could not load: {}", error.what());
        return;
    }

    const Engine::PhaseScope scope(*engine, Engine::Phase::Lifecycle);
    engine->reportError(error);
}

// A hook that clears the stack takes its scene away, so the event is published only for a scene that is still there.
void SceneManager::enterScene(const std::shared_ptr<Scene>& scene) {
    const std::shared_ptr<SceneLoad> load = std::exchange(scene->loading, {});
    stack.push_back(scene);
    scene->state = Scene::State::Entering;
    const Engine::PhaseScope scope(*engine, Engine::Phase::Lifecycle);
    scene->enter(*engine, load->getParameters());

    if (scene->state == Scene::State::Entering) {
        publish<SceneEntered>(*scene);
    }

    // The tweens that came with the scene play from their start in the next frame, whatever time its hook took to build it.
    if (TweenManager* tweens = engine->findService<TweenManager>()) {
        tweens->holdNew();
    }
}

void SceneManager::exitScene(const std::shared_ptr<Scene>& scene) {
    scene->state = Scene::State::Exiting;
    const Engine::PhaseScope scope(*engine, Engine::Phase::Lifecycle);
    scene->exit(*engine);
    scene->state = Scene::State::Exited;
    publish<SceneExited>(*scene);
}

// A scene that unloads stops its load when it still runs, and everything it owns ends even when its hook fails.
void SceneManager::unloadScene(const std::shared_ptr<Scene>& scene) {
    if (const std::shared_ptr<SceneLoad> load = std::exchange(scene->loading, {})) {
        load->cancel();
    }

    FailureList failures;
    try {
        const Engine::PhaseScope scope(*engine, Engine::Phase::Lifecycle);
        scene->unload(*engine);
    } catch (...) {
        failures.add(std::current_exception());
    }

    scene->lifetime.restart();
    scene->connections.clear();
    if (const std::shared_ptr<nodes::World> world = std::exchange(scene->world, {})) {
        try {
            world->destroy();
        } catch (...) {
            failures.add(std::current_exception());
        }
    }

    scene->state = Scene::State::Unloaded;
    unloaded = true;

    failures.raise();

    publish<SceneUnloaded>(*scene);
}

// The change and the views of the last frame hold a scene only while it lives, so nothing of the engine keeps what it held once it unloaded.
void SceneManager::letGoOfUnloaded() {
    if (!std::exchange(unloaded, false)) {
        return;
    }

    if (pending && pending->from && pending->from->state == Scene::State::Unloaded) {
        pending->from.reset();
    }

    for (SceneView& view : views) {
        dropUnloaded(view);
    }

    dropUnloaded(plainView);
    static_cast<void>(engine->getEvents().emit(Engine::MemoryReclaim{}));
}

void SceneManager::dropUnloaded(SceneView& view) {
    std::erase_if(view.scenes, [](const std::shared_ptr<Scene>& scene) { return scene->state == Scene::State::Unloaded; });
}

// A scene that leaves unloads even when its exit fails, so what it owns always ends, and the first failure is raised again.
void SceneManager::retire(const std::shared_ptr<Scene>& scene) {
    FailureList failures;
    try {
        exitScene(scene);
    } catch (...) {
        failures.add(std::current_exception());
    }

    try {
        unloadScene(scene);
    } catch (...) {
        failures.add(std::current_exception());
    }

    failures.raise();
}

void SceneManager::coverScene(const std::shared_ptr<Scene>& scene) {
    scene->state = Scene::State::Covered;
    setWorldPaused(*scene, true);
    const Engine::PhaseScope scope(*engine, Engine::Phase::Lifecycle);
    scene->covered(*engine);

    if (scene->state == Scene::State::Covered) {
        publish<SceneCovered>(*scene);
    }
}

void SceneManager::uncoverScene(const std::shared_ptr<Scene>& scene) {
    scene->state = Scene::State::Entering;
    setWorldPaused(*scene, false);
    const Engine::PhaseScope scope(*engine, Engine::Phase::Lifecycle);
    scene->uncovered(*engine);

    if (scene->state == Scene::State::Entering) {
        publish<SceneUncovered>(*scene);
    }
}

void SceneManager::setWorldPaused(const Scene& scene, bool value) noexcept {
    if (scene.world) {
        scene.world->setPaused(value);
    }
}

void SceneManager::release(const std::shared_ptr<Scene>& scene, bool exitNow) {
    scene->state = Scene::State::Exiting;
    if (exitNow) {
        retire(scene);
        return;
    }

    leaving.push_back(scene);
}

// Leaving scenes exit in the order they left, from the top down, and every one leaves even when another one fails.
void SceneManager::exitLeaving() {
    const std::vector<std::shared_ptr<Scene>> exiting = std::exchange(leaving, {});
    outgoing.clear();
    FailureList failures;
    for (const std::shared_ptr<Scene>& scene : exiting) {
        try {
            retire(scene);
        } catch (...) {
            failures.add(std::current_exception());
        }
    }

    failures.raise();
}

float SceneManager::getProgress(const Change& change) const {
    const Transition& transition = change.options.transition;
    const float fraction = transition.duration > 0.0F ? std::min(change.elapsed / transition.duration, 1.0F) : 1.0F;
    return transition.ease.apply(fraction);
}

bool SceneManager::isFinished(const Change& change) const {
    return change.options.transition.duration <= 0.0F || change.elapsed >= change.options.transition.duration;
}

void SceneManager::fixedUpdate(const FrameClock& clock) {
    if (canProcessTop(clock)) {
        const FrameScope scope(*this);
        getTopShared()->fixedUpdate(*engine, static_cast<float>(clock.getFixedStep()));
    }
}

// The walk goes over a copy of the stack, because asking a scripted scene whether it is transparent runs Lua, and the copy reuses the storage of the list it goes into.
void SceneManager::copyVisible(std::vector<std::shared_ptr<Scene>>& scenes) const {
    scenes.assign(stack.begin(), stack.end());
    std::size_t first = scenes.size();
    while (first > 0) {
        --first;
        if (!scenes[first]->isTransparent()) {
            break;
        }
    }

    scenes.erase(scenes.begin(), scenes.begin() + static_cast<std::ptrdiff_t>(first));
}

bool SceneManager::isAlive(const Scene& scene) const noexcept {
    const auto matches = [&scene](const std::shared_ptr<Scene>& candidate) { return candidate.get() == &scene; };
    return std::any_of(stack.begin(), stack.end(), matches) || std::any_of(leaving.begin(), leaving.end(), matches);
}

bool SceneManager::isEffectShown() const noexcept {
    return pending && pending->options.transition.effect && (pending->phase == Phase::Out || pending->phase == Phase::Covered || pending->phase == Phase::In);
}

bool SceneManager::isShowingBothScenes() const noexcept {
    return isEffectShown() && !pending->covering;
}

// Both images have the pixel size of the viewport, so a captured frame looks the same as the screen would, and keep the depth that the effect reads in a texture.
void SceneManager::prepareImages(const TransitionEffect& effect) {
    const math::Rect2D& pixels = engine->getService<graphics::Viewport>().getPixelRect();
    const int width = std::max(1, static_cast<int>(std::lround(pixels.width)));
    const int height = std::max(1, static_cast<int>(std::lround(pixels.height)));
    const std::optional<gpu::Device::PixelFormat> depthFormat = effect.getDepthFormat();
    if (outgoingImage.isValid() && outgoingImage.getWidth() == width && outgoingImage.getHeight() == height && outgoingImage.getOptions().depthFormat == depthFormat) {
        return;
    }

    const graphics::Texture::Options options{.filter = graphics::Texture::Filter::Linear};
    const graphics::RenderTarget::Options attachments{.depthFormat = depthFormat, .depthTexture = depthFormat.has_value(), .announcesLoss = false};
    outgoingImage = engine->getGraphics().createRenderTarget(width, height, options, attachments);
    incomingImage = engine->getGraphics().createRenderTarget(width, height, options, attachments);
}

// The image of a fading loading view has the size of the other images, which the views of the frame prepared.
void SceneManager::prepareLoadingImage() {
    if (loadingImage.isValid() && loadingImage.getWidth() == outgoingImage.getWidth() && loadingImage.getHeight() == outgoingImage.getHeight()) {
        return;
    }

    loadingImage = engine->getGraphics().createRenderTarget(outgoingImage.getWidth(), outgoingImage.getHeight(), {.filter = graphics::Texture::Filter::Linear}, {.announcesLoss = false});
}

void SceneManager::endTransition() noexcept {
    outgoing.clear();
    outgoingImage = {};
    incomingImage = {};
    loadingImage = {};
}

// A loading view over scenes that keep running draws in a view of its own after theirs. The out phase renders the current scenes into the outgoing image with the incoming image empty, the covered screen draws the covered frame with the loading view on top and no scene renders, and the in phase renders the scenes after the change into the incoming image, next to the scenes still leaving through an effect that shows both scenes.
void SceneManager::prepareViews() {
    openedView.reset();
    if (!isEffectShown()) {
        // The scenes draw with their interface before the loading view, which the interface of no scene, such as a GUI of the view, draws over.
        const bool covered = isLoadingViewShown() && !stack.empty();
        resetViews(covered ? 2 : 1);
        copyVisible(views[0].scenes);
        views[0].covered = covered;
        views.back().current = true;
        return;
    }

    const std::shared_ptr<Change> change = pending;
    prepareImages(*change->options.transition.effect);
    switch (change->phase) {
    case Phase::Out:
        resetViews(3);
        copyVisible(views[0].scenes);
        views[0].target = outgoingImage;
        views[0].current = true;
        views[1].target = incomingImage;
        views[2].effect = true;
        break;
    case Phase::Covered:
        if (change->fading) {
            prepareLoadingImage();
            resetViews(2);
            views[0].target = loadingImage;
            views[0].current = true;
            views[0].effect = true;
            views[1].effect = true;
            break;
        }

        resetViews(1);
        views[0].current = true;
        views[0].effect = true;
        break;
    case Phase::Start:
    case Phase::Load:
    case Phase::In: {
        const std::size_t incoming = change->exited ? 0 : 1;
        resetViews(incoming + 2);

        if (incoming != 0) {
            views[0].scenes.assign(outgoing.begin(), outgoing.end());
            views[0].target = outgoingImage;
        }

        copyVisible(views[incoming].scenes);
        views[incoming].target = incomingImage;
        views[incoming].current = true;
        views[incoming + 1].effect = true;
        break;
    }
    }
}

void SceneManager::openView(std::size_t index) noexcept {
    openedView = index;
}

void SceneManager::closeView() noexcept {
    openedView.reset();
}

const SceneView* SceneManager::findView(bool current) {
    if (openedView) {
        return &views[*openedView];
    }

    const auto running = std::ranges::find_if(views, &SceneView::current);
    if (!current || running == views.end()) {
        return nullptr;
    }

    // A plugin that provides the views shows the scenes that a loading view covers in its current view too.
    plainView.scenes.clear();
    for (const SceneView& view : views) {
        if (view.current || view.covered) {
            plainView.scenes.insert(plainView.scenes.end(), view.scenes.begin(), view.scenes.end());
        }
    }

    plainView.current = true;
    return &plainView;
}

// The views of the last frame stay, so their lists of scenes keep their storage from one frame to the next, and each one starts empty.
void SceneManager::resetViews(std::size_t count) {
    views.resize(count);
    for (SceneView& view : views) {
        view.scenes.clear();
        view.target = {};
        view.current = false;
        view.effect = false;
        view.covered = false;
    }
}

// A scene that leaves while an earlier one renders, through a clear, draws nothing more, and the loading view draws above the scenes of the current view.
void SceneManager::render(const SceneView& view) {
    for (const std::shared_ptr<Scene>& scene : view.scenes) {
        if (isAlive(*scene)) {
            scene->render(*engine);
        }
    }

    if (view.current && isLoadingViewShown()) {
        const std::shared_ptr<Change> change = pending;
        change->options.loading->render(*engine, getLoadingProgress(*change));
    }
}

void SceneManager::ui(const SceneView& view) {
    for (const std::shared_ptr<Scene>& scene : view.scenes) {
        if (isAlive(*scene)) {
            scene->ui(*engine);
        }
    }

    if (view.current && isLoadingViewShown()) {
        const std::shared_ptr<Change> change = pending;
        change->options.loading->ui(*engine, getLoadingProgress(*change));
    }
}

Connection SceneManager::addEffect(std::string name, EffectFactory factory, Lifetime owner) {
    if (name.empty()) {
        throw std::invalid_argument("A transition effect needs a name.");
    }

    if (!factory) {
        throw std::invalid_argument("The transition effect \"" + name + "\" needs a function that makes it.");
    }

    auto entry = std::make_shared<EffectEntry>();
    entry->manager = this;
    entry->name = std::move(name);
    entry->factory = std::move(factory);
    entry->owner = std::move(owner);
    if (!NameSuccession::join(effects, entry)) {
        throw std::invalid_argument("Another transition effect already has the name \"" + entry->name + "\". Give the effect another name.");
    }

    return Connection(std::weak_ptr<Connection::Link>(entry));
}

std::shared_ptr<TransitionEffect> SceneManager::makeEffect(std::string_view name, const TransitionEffect::Options& options) const {
    auto found = effects.find(name);
    if (found == effects.end() || !found->second->isConnected()) {
        found = effects.find(BuiltInName::write(name));
    }

    if (found == effects.end() || !found->second->isConnected() || found->second->blocked) {
        return nullptr;
    }

    return found->second->factory(options);
}

void SceneManager::EffectEntry::disconnect() {
    if (SceneManager* const owning = std::exchange(manager, nullptr)) {
        NameSuccession::leave(owning->effects, *this);
    }
}

// The covered screen draws the effect at its switch progress, where it covers the screen, and the in phase of an effect that covers the screen never goes back below it.
float SceneManager::getEffectProgress(const Change& change) const {
    const float progress = getProgress(change);
    const float covered = change.options.transition.effect->getSwitchProgress();
    if (change.phase == Phase::Covered) {
        return covered;
    }

    return change.covering && change.phase == Phase::In ? std::max(progress, covered) : progress;
}

std::optional<TransitionEffect::Placement> SceneManager::getPlacement(const SceneView& view) const {
    if (!isEffectShown() || !view.target.isValid()) {
        return TransitionEffect::Placement{};
    }

    if (view.target == loadingImage) {
        return TransitionEffect::Placement{.opacity = getLoadingViewOpacity()};
    }

    const TransitionEffect& effect = *pending->options.transition.effect;
    const float progress = getEffectProgress(*pending);
    if (view.target == outgoingImage) {
        return effect.getPlacement(TransitionEffect::Image::Outgoing, progress);
    }

    return view.target == incomingImage ? effect.getPlacement(TransitionEffect::Image::Incoming, progress) : TransitionEffect::Placement{};
}

void SceneManager::renderTransition(const SceneView& view) {
    if (!isEffectShown()) {
        return;
    }

    // A scripted effect may clear the stack while it renders, which drops the change, so the change stays held until the end.
    const std::shared_ptr<Change> change = pending;
    const std::shared_ptr<TransitionEffect> effect = change->options.transition.effect;
    effect->render(*engine, {.outgoing = outgoingImage, .incoming = incomingImage}, getEffectProgress(*change));

    if (pending != change || !change->fading || view.current) {
        return;
    }

    // The loading view that fades out rendered over the covered frame into its own image, which now blends over the covered frame of the screen.
    graphics::ScreenCanvas& canvas = engine->getScreenCanvas();
    canvas.begin({});
    canvas.drawImage(loadingImage.getTexture(), canvas.getBounds(), graphics::BlendMode::Type::Alpha, math::Color::white().withAlpha(getLoadingViewOpacity()));
}

} // namespace haylen::core
