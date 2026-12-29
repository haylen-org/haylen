#pragma once

#include <cstdint>
#include <exception>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/FunctionTraits.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/scenes/ViewsClient.hpp"

namespace haylen::core {

class Engine;
class Kernel;

// The face of C++ of a plugin of the contract, which the built-in plugins and the plugins of C++ apps derive from. It fills its definition in `define`, through the same contract that plugins of C and other languages fill in their entry, and runs its functions on the frame thread, while `startProcess` and `stopProcess` of a plugin of the process run on the main thread of the platform.
class Plugin {
  public:
    // What a hook of a stage receives: the number of the frame, the seconds since the last frame, the seconds of the fixed step in `haylen.stage.fixedUpdate`, the view of `haylen.scenes.Views` that the frame renders in `haylen.stage.render` and `haylen.stage.ui`, and whether the frame draws the app.
    struct StageContext {
        std::uint64_t frame = 0;
        float delta = 0.0F;
        float step = 0.0F;
        std::optional<scenes::ViewsClient::View> view{};
        bool drawing = false;
    };

    virtual ~Plugin() = default;

    virtual void define(PluginDefinition& definition) = 0;

    virtual void start(Engine& engine);
    virtual void stop(Engine& engine);
    virtual void startProcess(Kernel& kernel);
    virtual void stopProcess(Kernel& kernel);

    // Lets go of what the plugin holds of other plugins, such as the runtime of scripts that keep objects of them. It runs once every plugin of the scope stopped and before the first one is destroyed, in the reverse order of the start, also for a plugin whose start failed, so the last call to an object always finds the plugin that made it.
    virtual void releaseObjects() noexcept;

    // The lifetime of the part of the plugin that runs, which starts with the part and ends when it stops, so what the plugin registers under it, such as a listener or a request of frames, ends with it. A plugin of the process has a lifetime for the process, from `startProcess` on, and one for each engine, which takes its place from `start` until `stop`, so what it registers for the process outlives every engine. A part that fails to start ends its lifetime.
    [[nodiscard]] Lifetime getLifetime() const noexcept {
        return getPart().source.getLifetime();
    }

    // The owner of the contract that ends with the lifetime of the part that runs, which a plugin hands from its start on to the services that take a `HaylenOwner`, so what it registers there leaves right before `stop` or `stopProcess`. Throws `std::logic_error` before the start and from the stop on.
    [[nodiscard]] HaylenOwner getOwner();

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
    // The lifetime of the plugin in the process or in the engine that runs it, with its owner of the contract once the plugin asked for one.
    struct Part {
        LifetimeSource source;
        HaylenOwner owner = 0;

        void end() noexcept {
            owner = 0;
            source.end();
        }
    };

    template <auto Method> void runHook(const HaylenStageContext& context) {
        using Class = typename FunctionTraits<decltype(Method)>::Class;
        const auto* view = static_cast<const HaylenScenesViewsView*>(context.view);
        const StageContext stage{.frame = context.frame, .delta = static_cast<float>(context.delta), .step = static_cast<float>(context.step), .view = view != nullptr ? std::optional(scenes::ViewsClient::View::fromC(*view)) : std::nullopt, .drawing = context.drawing};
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

    // The part of the process runs alone while no engine runs the plugin.
    [[nodiscard]] const Part& getPart() const noexcept {
        return startedEngine == nullptr && startedKernel != nullptr ? processPart : enginePart;
    }

    Part processPart;
    Part enginePart;
    std::string describedId;
    Engine* startedEngine = nullptr;
    Kernel* startedKernel = nullptr;

    // A part that stops keeps its place until its stop returned, so nothing that it registers meanwhile falls to the part of the process.
    bool stopping = false;
    std::exception_ptr keptFailure;
};

template <auto Method> void PluginDefinition::hook(std::string_view stage, Order order) {
    hook(stage, &Plugin::runStage<Method>, std::move(order));
}

template <auto Method> void PluginDefinition::hookLaunch(std::string_view phase, Order order) {
    hookLaunch(phase, &Plugin::runLaunch<Method>, std::move(order));
}

} // namespace haylen::core
