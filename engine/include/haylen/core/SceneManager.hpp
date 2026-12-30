#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/AppError.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LoadingView.hpp"
#include "haylen/core/MotionReduction.hpp"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/core/SceneView.hpp"
#include "haylen/core/TransitionEffect.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/EasingCurve.hpp"
#include "haylen/scenes/Outcome.hpp"

namespace haylen::core {

// Stack of scenes that changes through one pipeline. A change starts at the next update, loads the next scene of a push or a replace through its load hook and plays its transition on real time, so it runs even while the game is paused. An effect that covers the screen covers the current scenes, changes the stack at full cover, holds the covered frame while the next scene loads and then reveals it. An effect that shows both scenes loads the next scene while the current scenes stay on screen, and then plays with both scenes alive until the leaving scenes exit at its exit point. A change without an effect loads and then switches at once. Changes requested during a change wait for it in request order, besides those that the frames of a scene ask for again and again, which `FrameScope` drops, and scenes publish their lifecycle and the phases of each transition on the event bus of the engine.
class SceneManager final {
  public:
    struct Transition {
        float duration = 0.0F;
        math::EasingCurve ease{};

        // Draws the transition. A transition with a duration needs one.
        std::shared_ptr<TransitionEffect> effect{};

        // Holds back input events of the scenes and the action map until the next scene entered and the effect begins to reveal it, including its load, or until the change ends for an effect that shows both scenes.
        bool blockInput = true;

        // What the transition does while the system asks for reduced motion, which the change reads when it starts.
        MotionReduction motionReduction = MotionReduction::Keep;
    };

    // How a change or a preload ended: done, dropped by a clear or by cancelling the preload, or failed because the next scene could not load.
    struct Result {
        scenes::Outcome outcome = scenes::Outcome::Completed;
        std::optional<core::AppError> error{};
    };

    using Completion = std::function<void(const Result& result)>;

    // The options of `push` and `replace`.
    struct Options {
        Transition transition{};

        // Reaches the load and enter hooks of the next scene.
        Variant parameters{};

        // Shows while the next scene loads, once the load took longer than `loadingDelay`, and stays for at least `minLoadingTime` once it appears. Without a view the covered frame of the transition shows, or the current scenes.
        std::shared_ptr<LoadingView> loading{};
        float loadingDelay = 0.0F;
        float minLoadingTime = 0.0F;

        // A view over the covered frame of an effect that covers the screen then fades out into it over this many seconds, where zero removes it at once.
        float loadingFadeOut = 0.25F;

        // With an effect that covers the screen, the replaced scene exits and unloads at full cover before the next scene loads, for a lower peak of memory. Turned off, the next scene loads while the transition covers the screen and the replaced scene stays loaded until the next scene loaded.
        bool unloadBeforeLoad = true;

        // Runs once the change ended, unless its owner ended first.
        Completion completion{};
        Lifetime owner{};
    };

    // The events of the lifecycle of each scene, which carry the scene.
    struct SceneLoading {
        const Scene* scene = nullptr;

        static void describe(TypeBuilder<SceneLoading>& type) {
            type.name("SceneLoading").category(TypeDescriptor::Category::Event).field<&SceneLoading::scene>("scene");
        }
    };
    struct SceneLoaded {
        const Scene* scene = nullptr;

        static void describe(TypeBuilder<SceneLoaded>& type) {
            type.name("SceneLoaded").category(TypeDescriptor::Category::Event).field<&SceneLoaded::scene>("scene");
        }
    };
    struct SceneEntered {
        const Scene* scene = nullptr;

        static void describe(TypeBuilder<SceneEntered>& type) {
            type.name("SceneEntered").category(TypeDescriptor::Category::Event).field<&SceneEntered::scene>("scene");
        }
    };
    struct SceneExited {
        const Scene* scene = nullptr;

        static void describe(TypeBuilder<SceneExited>& type) {
            type.name("SceneExited").category(TypeDescriptor::Category::Event).field<&SceneExited::scene>("scene");
        }
    };
    struct SceneUnloaded {
        const Scene* scene = nullptr;

        static void describe(TypeBuilder<SceneUnloaded>& type) {
            type.name("SceneUnloaded").category(TypeDescriptor::Category::Event).field<&SceneUnloaded::scene>("scene");
        }
    };
    struct SceneCovered {
        const Scene* scene = nullptr;

        static void describe(TypeBuilder<SceneCovered>& type) {
            type.name("SceneCovered").category(TypeDescriptor::Category::Event).field<&SceneCovered::scene>("scene");
        }
    };
    struct SceneUncovered {
        const Scene* scene = nullptr;

        static void describe(TypeBuilder<SceneUncovered>& type) {
            type.name("SceneUncovered").category(TypeDescriptor::Category::Event).field<&SceneUncovered::scene>("scene");
        }
    };
    struct SceneExitTransitionStarted {
        const Scene* scene = nullptr;

        static void describe(TypeBuilder<SceneExitTransitionStarted>& type) {
            type.name("SceneExitTransitionStarted").category(TypeDescriptor::Category::Event).field<&SceneExitTransitionStarted::scene>("scene");
        }
    };
    struct SceneEnterTransitionFinished {
        const Scene* scene = nullptr;

        static void describe(TypeBuilder<SceneEnterTransitionFinished>& type) {
            type.name("SceneEnterTransitionFinished").category(TypeDescriptor::Category::Event).field<&SceneEnterTransitionFinished::scene>("scene");
        }
    };

    // A load that failed, with the scene and its error, which scripts read as the message of the error. A listener that consumes it takes the failure of the change that waited for the load, so neither the log nor the error screen reports it, and it may route the app to another scene.
    struct SceneLoadFailed {
        const Scene* scene = nullptr;
        const core::AppError* error = nullptr;

        static void describe(TypeBuilder<SceneLoadFailed>& type) {
            type.name("SceneLoadFailed").category(TypeDescriptor::Category::Event).field<&SceneLoadFailed::scene>("scene");
        }
    };

    // The phases of a transition, which carry the top scenes before and after its change. After a failed load, the scene after is the one the change reveals again.
    struct TransitionOutStarted {
        const Scene* from = nullptr;
        const Scene* to = nullptr;

        static void describe(TypeBuilder<TransitionOutStarted>& type) {
            type.name("TransitionOutStarted").category(TypeDescriptor::Category::Event).field<&TransitionOutStarted::from>("from").field<&TransitionOutStarted::to>("to");
        }
    };
    struct TransitionOutFinished {
        const Scene* from = nullptr;
        const Scene* to = nullptr;

        static void describe(TypeBuilder<TransitionOutFinished>& type) {
            type.name("TransitionOutFinished").category(TypeDescriptor::Category::Event).field<&TransitionOutFinished::from>("from").field<&TransitionOutFinished::to>("to");
        }
    };
    // The scene that left is null in both events of the in half once it unloaded, since the engine lets go of it then.
    struct TransitionInStarted {
        const Scene* from = nullptr;
        const Scene* to = nullptr;

        static void describe(TypeBuilder<TransitionInStarted>& type) {
            type.name("TransitionInStarted").category(TypeDescriptor::Category::Event).field<&TransitionInStarted::from>("from").field<&TransitionInStarted::to>("to");
        }
    };
    struct TransitionInFinished {
        const Scene* from = nullptr;
        const Scene* to = nullptr;

        static void describe(TypeBuilder<TransitionInFinished>& type) {
            type.name("TransitionInFinished").category(TypeDescriptor::Category::Event).field<&TransitionInFinished::from>("from").field<&TransitionInFinished::to>("to");
        }
    };

    // Registers the events that scenes and transitions publish.
    static void addEvents(TypeRegistry& types);

    static constexpr std::string_view kService = "haylen.core.SceneManager";

    SceneManager() = default;
    ~SceneManager();

    SceneManager(const SceneManager&) = delete;
    SceneManager& operator=(const SceneManager&) = delete;

    // Brings a scene that is not on the stack. A preloaded scene keeps the `parameters` of its preload, and a scene that unloaded may come again.
    void push(std::shared_ptr<Scene> scene);
    void push(std::shared_ptr<Scene> scene, Options options);
    void replace(std::shared_ptr<Scene> scene);
    void replace(std::shared_ptr<Scene> scene, Options options);
    void pop();
    void pop(Transition transition, Completion completion = {}, Lifetime owner = {});

    // Pops scenes until `level` scenes remain, from the top down, and resumes the scene left on top. A stack with `level` scenes or fewer stays as it is.
    void popTo(std::size_t level);
    void popTo(std::size_t level, Transition transition, Completion completion = {}, Lifetime owner = {});
    void popToRoot();
    void popToRoot(Transition transition, Completion completion = {}, Lifetime owner = {});

    // Starts loading a scene in the background. A later push or replace of the scene takes it without loading it again, and waits only for the rest of its load. The completion runs once the load ended, unless its owner ended first.
    void preload(std::shared_ptr<Scene> scene, Variant parameters = {}, Completion completion = {}, Lifetime owner = {});

    // Unloads a preloaded scene that no change took, stopping its load when it still runs.
    void cancelPreload(const Scene& scene);

    // Returns whether the scene is preloaded and no change took it yet, which `cancelPreload` takes.
    [[nodiscard]] bool isPreloaded(const Scene& scene) const;

    // Takes the engine whose scenes the manager runs, once the built-in plugin `haylen.scenes` starts.
    void start(Engine& owner) noexcept {
        engine = &owner;
    }

    // Removes every scene at once, from the top down, together with the scenes still leaving, loading or preloaded, and drops pending changes.
    void clear();

    // Removes every scene as `clear` does, lets go of the views of the last frame and takes no change and no preload from then on, which the stop of the app needs.
    void close();

    [[nodiscard]] Scene* getTop() const noexcept;

    // Returns the scene at the index, counted from the bottom of the stack.
    [[nodiscard]] Scene& at(std::size_t index) const;

    [[nodiscard]] std::size_t size() const noexcept {
        return stack.size();
    }
    [[nodiscard]] bool empty() const noexcept {
        return stack.empty();
    }
    [[nodiscard]] auto begin() const noexcept {
        return stack.begin();
    }
    [[nodiscard]] auto end() const noexcept {
        return stack.end();
    }
    [[nodiscard]] std::optional<std::size_t> find(const Scene& scene) const noexcept;

    [[nodiscard]] bool isTransitioning() const noexcept {
        return pending != nullptr;
    }

    // Whether a change holds the input back. A scene that a covering effect reveals hears it already, so the person acts on what they see and no press gets lost.
    [[nodiscard]] bool isInputBlocked() const noexcept {
        const bool revealing = pending && pending->covering && pending->phase == Phase::In;
        return pending && pending->options.transition.blockInput && !revealing;
    }

    // Whether the scene hears the input of the player now: it is the top scene, it is not covered, its process mode runs in the current pause state, no change holds the input back and no error stopped the app.
    [[nodiscard]] bool isTakingInput(const Scene& scene) const;
    [[nodiscard]] bool isLoadingViewShown() const noexcept {
        return pending && pending->viewShown;
    }

    // Whether a transition draws the scenes before and after the change at once, as a slide does, instead of covering the screen between them.
    [[nodiscard]] bool isShowingBothScenes() const noexcept;

    // Returns how much of the loading view still shows, which falls from 1 to 0 while it fades out.
    [[nodiscard]] float getLoadingViewOpacity() const noexcept;

    // Returns the mode of the scene at the index with `Inherit` resolved against the scenes below it.
    [[nodiscard]] ProcessMode getProcessMode(std::size_t index) const;

    // Tells every scene that the new pause state stops or starts, from the bottom of the stack up. The engine calls it when the game pause changes.
    void notifyPauseChange(bool gamePaused);

    // Works out the views of the frame about to render: the visible scenes straight onto the screen or, during a transition, the images of the scenes before and after the change and the screen the effect draws on, which renders last.
    void prepareViews();

    // The views that `prepareViews` worked out, in the order they render, which plugins read while the frame renders.
    [[nodiscard]] const std::vector<SceneView>& getViews() const noexcept {
        return views;
    }

    // The provider of the views opens the view of the manager that renders next and closes it, so what draws in it knows the scenes and the image of that view.
    void openView(std::size_t index) noexcept;
    void closeView() noexcept;

    // What the manager shows in the view that the frame renders: the view that is open, or the scenes that the app runs in the current view of a plugin that provides the views itself, without the image and the effect of a change. Null for any other view.
    [[nodiscard]] const SceneView* findView(bool current);

    void fixedUpdate(const FrameClock& clock);
    void update(const FrameClock& clock);
    void lateUpdate(const FrameClock& clock);
    void render(const SceneView& view);
    void ui(const SceneView& view);

    using EffectFactory = std::function<std::shared_ptr<TransitionEffect>(const TransitionEffect::Options& options)>;

    // Names an effect that a renderer offers, such as `haylen.fade` of the 2D renderer, so a change asks for it by its name, as the transitions of Lua do. The renderers of the engine write their names in full, so an effect that an app names `fade` answers that name before them. The name is taken until the connection or its owner ends. Throws `std::invalid_argument` for an empty name, a factory that is empty or a name that another effect holds.
    Connection addEffect(std::string name, EffectFactory factory, Lifetime owner = {});

    // Makes the effect of the name, or else the one of the engine with that short name, with the options, or returns nothing for a name that no effect holds or whose effect is blocked.
    [[nodiscard]] std::shared_ptr<TransitionEffect> makeEffect(std::string_view name, const TransitionEffect::Options& options) const;

    // Draws the effect of the transition for a view that has one. While the loading view fades out, the current view renders the view over the covered frame into an image of its own, and the effect blends that image over the covered frame of the screen.
    void renderTransition(const SceneView& view);

    // How the image of a view shows on the screen in this frame, which the native views of its GUIs follow, or nothing while they have to stay hidden, as `TransitionEffect::getPlacement` tells. A view that draws straight onto the screen fills it.
    [[nodiscard]] std::optional<TransitionEffect::Placement> getPlacement(const SceneView& view) const;

    // Marks the code that the scene on top runs in every frame while it lives: the update hooks of the scene and the components of its world. Such code asks for a change in every frame in which its condition holds, such as a level whose player died, and gets it once: while a change that takes the scene off the stack waits or runs, no later frame asks for another one, and while a push does, no later frame asks for another push. What it asks for beyond that is dropped, its completion hears `Dropped` and the log says it once for each scene. Scopes nest.
    class FrameScope final {
      public:
        explicit FrameScope(SceneManager& manager) noexcept : scenes(manager) {
            scenes.scopes += scenes.scopeDepth++ == 0 ? 1U : 0U;
        }
        ~FrameScope() {
            --scenes.scopeDepth;
        }

        FrameScope(const FrameScope&) = delete;
        FrameScope& operator=(const FrameScope&) = delete;

      private:
        SceneManager& scenes;
    };

  private:
    // An effect that a renderer named and the link of its connection, which ends once the effect leaves.
    struct EffectEntry final : Connection::Link {
        SceneManager* manager = nullptr;
        std::string name;
        EffectFactory factory;
        Lifetime owner;
        std::shared_ptr<EffectEntry> previous;
        bool blocked = false;

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override {
            return manager != nullptr && !owner.isEnded();
        }
        void setBlocked(bool value) override {
            blocked = value;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }
    };

    // A transition that shortens under reduced motion plays this many times faster.
    static constexpr float kShortenedSpeed = 4.0F;

    enum class Operation : std::uint8_t {
        Push,
        Replace,
        Pop,
        PopTo,
    };

    // A change starts, loads first for an effect that shows both scenes, hides the current scenes in its out phase, waits on the covered screen for the next scene with an effect that covers it, and shows the next scenes in its in phase.
    enum class Phase : std::uint8_t {
        Start,
        Load,
        Out,
        Covered,
        In,
    };

    struct Change {
        Operation operation = Operation::Push;
        std::shared_ptr<Scene> scene{};
        std::size_t level = 0;
        Options options;
        Phase phase = Phase::Start;

        // The scene whose frame asked for the change and the frame scope that it asked in, or none for a change that anything else asked for.
        std::weak_ptr<Scene> asker{};
        std::uint64_t scope = 0;
        std::shared_ptr<Scene> from{};
        std::optional<core::AppError> failure{};
        float elapsed = 0.0F;

        // The out phase, the in phase or the fade of the loading view started since the last update, so the time of the frame that started it does not count.
        bool fresh = false;
        float waited = 0.0F;
        float shown = 0.0F;
        float faded = 0.0F;
        bool covering = false;
        bool viewShown = false;
        bool fading = false;
        bool exited = true;
        bool outFinished = false;

        // The change had to wait for its load in an earlier update, so the time of the update that ends the wait went to waiting too.
        bool blocked = false;

        // A listener consumed the event of the failed load, so the change reports the failure nowhere else.
        bool failureTaken = false;
    };

    // Fills the list with the scenes that render, from the lowest opaque scene up to the top.
    void copyVisible(std::vector<std::shared_ptr<Scene>>& scenes) const;
    void resetViews(std::size_t count);

    // Returns whether the scene has to load before it enters, which a scene that never loaded or that unloaded has.
    [[nodiscard]] static bool needsLoad(const Scene* scene) noexcept;
    [[nodiscard]] static SceneLoad::Progress getLoadingProgress(const Change& change);

    void request(Change change);

    // Whether the frames of the scene on top asked for the change before, so it asks for nothing new.
    [[nodiscard]] bool isRepeated(const Change& change) const;
    void drop(Change change);
    void advance(float deltaSeconds);
    [[nodiscard]] bool step(const std::shared_ptr<Change>& change, float& remaining);
    [[nodiscard]] bool stepLoad(const std::shared_ptr<Change>& change, float& remaining);
    [[nodiscard]] bool stepOut(const std::shared_ptr<Change>& change, float& remaining);
    [[nodiscard]] bool stepCovered(const std::shared_ptr<Change>& change, float& remaining);
    [[nodiscard]] bool stepIn(const std::shared_ptr<Change>& change, float& remaining);
    void start(const std::shared_ptr<Change>& change);
    void coverScreen(const std::shared_ptr<Change>& change);
    void revealScene(const std::shared_ptr<Change>& change);
    void restoreScenes(const std::shared_ptr<Change>& change);
    void switchScenes(const std::shared_ptr<Change>& change);
    void finish(const std::shared_ptr<Change>& change);

    // Ends the pending change and makes the next queued change pending.
    void takeNext() noexcept;
    void abandon(Change& change);
    void reportFailure(const Change& change, bool currentKept);

    // Moves time on for the load of the change and its loading view, and returns whether the change may go on.
    [[nodiscard]] bool waitForLoad(const std::shared_ptr<Change>& change, float deltaSeconds);
    void showLoadingView(const std::shared_ptr<Change>& change);
    void hideLoadingView(Change& change);

    void startLoad(const std::shared_ptr<Scene>& scene, Variant parameters);

    // Turns a finished or failed load into the state and the events of its scene, and settles the preloads that wait for it.
    void settle(const std::shared_ptr<Scene>& scene);
    void settleLoads();
    void notifyWatchers(const Scene& scene, const Result& result);
    void unloadNotifying(const std::shared_ptr<Scene>& scene, const Result& result);

    // Takes scenes off the stack: they exit and unload at once, or wait in the leaving list for the exit point of an effect that shows both scenes.
    void release(const std::shared_ptr<Scene>& scene, bool exitNow);
    void exitLeaving();
    void letGoOfUnloaded();
    static void dropUnloaded(SceneView& view);
    void enterScene(const std::shared_ptr<Scene>& scene);
    void exitScene(const std::shared_ptr<Scene>& scene);
    void unloadScene(const std::shared_ptr<Scene>& scene);
    void retire(const std::shared_ptr<Scene>& scene);
    void coverScene(const std::shared_ptr<Scene>& scene);
    void uncoverScene(const std::shared_ptr<Scene>& scene);

    // The world of a covered scene pauses, since only the top scene updates.
    static void setWorldPaused(const Scene& scene, bool value) noexcept;
    template <typename Published> void publish(const Scene& scene);
    template <typename Published> void publishPhase(const Change& change);
    [[nodiscard]] const Scene* findPhaseTarget(const Change& change) const;
    void prepareImages(const TransitionEffect& effect);
    void prepareLoadingImage();
    void reduceMotion(Transition& transition) const;
    void endTransition() noexcept;
    [[nodiscard]] std::size_t getKeptLevel(const Change& change) const noexcept;
    [[nodiscard]] float getProgress(const Change& change) const;
    [[nodiscard]] float getEffectProgress(const Change& change) const;
    [[nodiscard]] bool isFinished(const Change& change) const;
    [[nodiscard]] bool isAlive(const Scene& scene) const noexcept;
    [[nodiscard]] bool isEffectShown() const noexcept;
    [[nodiscard]] std::shared_ptr<Scene> getTopShared() const noexcept;
    [[nodiscard]] bool canProcessTop(const FrameClock& clock) const;

    Engine* engine = nullptr;
    bool closed = false;
    std::vector<std::shared_ptr<Scene>> stack;
    std::vector<std::shared_ptr<Scene>> leaving;

    // Whether a scene unloaded that the engine did not let go of yet.
    bool unloaded = false;
    std::vector<std::shared_ptr<Scene>> outgoing;
    std::vector<std::shared_ptr<Scene>> preloaded;
    std::vector<std::pair<std::shared_ptr<Scene>, Completion>> watchers;
    graphics::RenderTarget outgoingImage;
    graphics::RenderTarget incomingImage;
    graphics::RenderTarget loadingImage;
    std::vector<SceneView> views;
    std::optional<std::size_t> openedView;

    // The scenes of the current view without its image and its effect, whose list keeps its storage between frames.
    SceneView plainView;
    std::shared_ptr<Change> pending;
    std::deque<std::shared_ptr<Change>> queue;

    // The frame scopes that opened so far, the ones open now and the scene whose dropped changes the log told about last.
    std::uint64_t scopes = 0;
    int scopeDepth = 0;
    std::weak_ptr<Scene> reported;
    std::map<std::string, std::shared_ptr<EffectEntry>, std::less<>> effects;
};

} // namespace haylen::core
