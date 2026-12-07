#pragma once

#include <cstdint>
#include <exception>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/FunctionTraits.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::platform {
struct Event;
}

namespace haylen::core {

class Engine;
class Kernel;
struct SceneView;

// The face of C++ of a plugin of the contract, which the built-in plugins and the plugins of C++ apps derive from. It fills its definition in `define`, through the same contract that plugins of C and other languages fill in their entry, and runs its functions on the frame thread, while `startProcess` and `stopProcess` of a plugin of the process run on the main thread of the platform.
class Plugin {
  public:
    // What a hook of a stage receives: the number of the frame, the seconds since the last frame, the seconds of the fixed step in `haylen.stage.fixedUpdate`, and the view of the frame in `haylen.stage.ui`.
    struct StageContext {
        std::uint64_t frame = 0;
        float delta = 0.0F;
        float step = 0.0F;
        const SceneView* view = nullptr;
    };

    virtual ~Plugin() = default;

    virtual void define(PluginDefinition& definition) = 0;

    virtual void start(Engine& engine);
    virtual void stop(Engine& engine);
    virtual void startProcess(Kernel& kernel);
    virtual void stopProcess(Kernel& kernel);

    // Hears the input of the player, keys, text, the mouse and touches, as the platform reports it. Every other fact, such as the app going to the background, reaches the plugin as an event of the event bus, which the plugin listens to from its `start`.
    virtual void event(Engine& engine, const platform::Event& event);

    // Whether the plugin takes the next press of the back button of the platform, such as the UI while a popup is open, so the press never leaves the app.
    [[nodiscard]] virtual bool isCapturingBack() const;

    // Whether the frame that just rendered drew everything the plugin had to draw, with nothing of it still loading, such as the UI while a picture it shows has not arrived. The engine asks it after each frame that renders, and the platform shows the app for the first time with such a frame.
    [[nodiscard]] virtual bool isFrameComplete() const;

    // Whether what the plugin draws still changes by itself, without input, such as a list that glides, a video that plays or particles that live, so an app that redraws only on change draws the next frame. The engine asks it before each frame of such an app, and a plugin answers it until what it shows rests.
    [[nodiscard]] virtual bool isAnimating() const;

    // Hears the package paths that changed while the app runs in development, after the assets read from them reloaded, so a plugin rebuilds what it built from files outside the asset cache.
    virtual void packageChanged(Engine& engine, std::span<const std::string> paths);

    // Fills the definition with the plugin, its lifecycle and what `define` declares.
    void describe(PluginDefinition& definition);

    // Throws again the failure of the last function of the plugin that the contract called and that failed, with its own type, so an error of a script keeps its stack.
    void rethrowFailure();

    template <auto Method> static HaylenResult runStage(void* self, const HaylenStageContext* context, HaylenError* error) noexcept {
        return ContractGuard::run(error, [self, context] { static_cast<Plugin*>(self)->runHook<Method>(*context); });
    }

    template <auto Method> static HaylenResult runLaunch(void* self, const HaylenKernel* kernel, HaylenError* error) noexcept {
        return ContractGuard::run(error, [self, kernel] { static_cast<Plugin*>(self)->runLaunchHook<Method>(findKernel(kernel)); });
    }

  private:
    template <auto Method> void runHook(const HaylenStageContext& context) {
        using Class = typename FunctionTraits<decltype(Method)>::Class;
        const StageContext stage{.frame = context.frame, .delta = static_cast<float>(context.delta), .step = static_cast<float>(context.step), .view = static_cast<const SceneView*>(context.view)};
        keep([this, &stage] { (static_cast<Class&>(*this).*Method)(*startedEngine, stage); });
    }

    template <auto Method> void runLaunchHook(Kernel& kernel) {
        using Class = typename FunctionTraits<decltype(Method)>::Class;
        keep([this, &kernel] { (static_cast<Class&>(*this).*Method)(kernel); });
    }

    // Runs a function of the plugin and keeps its failure, which the scope that called it throws again with its own type once the contract answered the failure.
    template <typename Body> void keep(Body&& body) {
        try {
            body();
        } catch (...) {
            keptFailure = std::current_exception();
            throw;
        }
    }

    void startEngine(Engine& engine);
    void stopEngine() noexcept;
    void startKernel(Kernel& kernel);
    void stopKernel() noexcept;
    [[nodiscard]] static Engine& findEngine(const HaylenKernel* kernel);
    [[nodiscard]] static Kernel& findKernel(const HaylenKernel* kernel);
    static HaylenResult startEntry(void* self, const HaylenKernel* kernel, HaylenError* error) noexcept;
    static void stopEntry(void* self) noexcept;
    static HaylenResult startProcessEntry(void* self, const HaylenKernel* kernel, HaylenError* error) noexcept;
    static void stopProcessEntry(void* self) noexcept;

    Engine* startedEngine = nullptr;
    Kernel* startedKernel = nullptr;
    std::exception_ptr keptFailure;
};

template <auto Method> void PluginDefinition::hook(std::string_view stage, Order order) {
    hook(stage, &Plugin::runStage<Method>, std::move(order));
}

template <auto Method> void PluginDefinition::hookLaunch(std::string_view phase, Order order) {
    hookLaunch(phase, &Plugin::runLaunch<Method>, std::move(order));
}

} // namespace haylen::core
