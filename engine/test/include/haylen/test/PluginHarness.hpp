#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

namespace haylen::test {

// Runs a plugin of the contract the way an engine runs it, through the definition that its entry fills, with the objects that a test hands it for the services that it requires or wraps, such as the objects of the fakes of the test kit. It hands every requirement and every wrapped service its object before the plugin starts, runs the launch phases of a plugin of the process and the hooks of a stage, finds the services that the plugin provides and stops and releases the plugin when the test ends, and every failure throws with the sentence that the plugin wrote.
class PluginHarness final {
  public:
    explicit PluginHarness(HaylenPluginEntry entry) {
        kernel.contractVersion = HAYLEN_CONTRACT_VERSION;
        kernel.self = this;
        kernel.intern = &PluginHarness::intern;
        kernel.findService = &PluginHarness::findService;

        HaylenPluginDefinition filled{};
        const HaylenResult result = entry(&kernel, &filled);
        if (result != HAYLEN_RESULT_OK) {
            throw std::runtime_error("The entry of the plugin failed with the code " + std::to_string(result) + ".");
        }

        if (filled.contractVersion != HAYLEN_CONTRACT_VERSION) {
            throw std::runtime_error("The plugin was built for version " + std::to_string(filled.contractVersion) + " of the plugin contract, and the test kit follows version " + std::to_string(HAYLEN_CONTRACT_VERSION) + ". Build it again with this SDK.");
        }

        definition = filled;
    }

    PluginHarness(const PluginHarness&) = delete;
    PluginHarness& operator=(const PluginHarness&) = delete;

    ~PluginHarness() {
        stop();
        if (definition.release != nullptr) {
            definition.release(definition.self);
        }
    }

    // Hands the plugin the object of a service, which every requirement and every wrapper of that service receives and which the kernel finds.
    void provide(std::string_view service, HaylenObject object) {
        services.push_back({std::string(service), object});
    }

    // Launches a plugin of the process scope as its process does before the first engine: the part of the process starts, once, and then the hooks of every launch phase up to this one, such as `haylen.launch.ready`, run once in the order of the phases and of the definition.
    void launch(std::string_view phase) {
        requireLaunchHook(phase);
        if (!processStarted) {
            prepare();
        }

        const auto last = static_cast<std::size_t>(std::ranges::find(kLaunchPhases, phase) - kLaunchPhases.begin());
        while (launchedPhases <= last) {
            const std::string_view current = kLaunchPhases[launchedPhases];
            launchedPhases += 1;
            runLaunchHooks(current);
        }
    }

    // Starts the plugin as an engine starts it: the process part of a plugin of the process scope first, unless `launch` started it, then the part of the engine.
    void start() {
        if (!processStarted) {
            prepare();
        }

        if (definition.scope == HAYLEN_PLUGIN_SCOPE_PROCESS) {
            resolveRequirements(true);
        }

        if (definition.start != nullptr) {
            Failure failure;
            check(definition.start(definition.self, &kernel, &failure.error), failure, "start");
        }

        started = true;
    }

    // Runs the hooks that the plugin adds to a stage, in the order of its definition, as one frame that lasts `delta` seconds and draws the app. Only the hooks of `haylen.stage.fixedUpdate` and of the stages that the plugin adds inside it receive a fixed step, of `delta` seconds too, as in an engine.
    void run(std::string_view stage, double delta = 1.0 / 60.0) {
        if (!started) {
            throw std::runtime_error(describe() + " has not started, so it runs no stage. Call \"start\" first.");
        }

        HaylenStageContext context{};
        context.header.type = HAYLEN_STAGE_CONTEXT_TYPE;
        context.stage = internName(stage);
        context.frame = frame;
        context.delta = delta;
        context.step = isFixed(stage) ? delta : 0.0;
        context.drawing = true;

        bool hooked = false;
        for (std::size_t index = 0; index < definition.stageCount; ++index) {
            const HaylenStageHook& hook = definition.stages[index];
            if (view(hook.stage) != stage) {
                continue;
            }

            Failure failure;
            check(hook.run(definition.self, &context, &failure.error), failure, std::string(stage));
            hooked = true;
        }

        if (!hooked) {
            throw std::runtime_error(describe() + " adds no hook to the stage \"" + std::string(stage) + "\".");
        }

        frame += 1;
    }

    // Stops what `launch` and `start` started, the part of the engine first, which the end of the test also does.
    void stop() noexcept {
        if (started && definition.stop != nullptr) {
            definition.stop(definition.self);
        }

        clearEngineServices();
        if (processStarted && definition.stopProcess != nullptr) {
            definition.stopProcess(definition.self);
        }

        started = false;
        processStarted = false;
        launchedPhases = 0;
    }

    // The object of a service that the plugin provides, which a test calls as other plugins would.
    [[nodiscard]] HaylenObject findProvision(std::string_view service) const {
        for (std::size_t index = 0; index < definition.provisionCount; ++index) {
            const HaylenServiceProvision& provision = definition.provisions[index];
            if (view(provision.service) == service) {
                return provision.object;
            }
        }

        throw std::runtime_error(describe() + " provides no service \"" + std::string(service) + "\".");
    }

    [[nodiscard]] const HaylenPluginDefinition& getDefinition() const noexcept {
        return definition;
    }

  private:
    // The launch phases of a process in the order they run.
    static constexpr std::array<std::string_view, 3> kLaunchPhases{"haylen.launch.early", "haylen.launch.platform", "haylen.launch.ready"};

    struct Service {
        std::string name;
        HaylenObject object{};
    };

    // Receives the sentence that a function of the plugin writes when it fails.
    struct Failure {
        std::string message;
        HaylenError error{this, &Failure::write};

        Failure() = default;
        Failure(const Failure&) = delete;
        Failure& operator=(const Failure&) = delete;

        static void write(void* user, HaylenString text, HaylenString) {
            static_cast<Failure*>(user)->message.assign(text.data, text.size);
        }
    };

    static std::string_view view(HaylenString text) noexcept {
        return {text.data, text.size};
    }

    static HaylenName intern(void* self, HaylenString name) {
        return static_cast<PluginHarness*>(self)->internName(view(name));
    }

    static HaylenResult findService(void* self, HaylenString service, HaylenObject* found, HaylenError* error) {
        const Service* provided = static_cast<PluginHarness*>(self)->find(view(service));
        if (provided != nullptr) {
            *found = provided->object;
            return HAYLEN_RESULT_OK;
        }

        if (error != nullptr && error->write != nullptr) {
            const std::string message = "The test provides no object of the service \"" + std::string(view(service)) + "\".";
            error->write(error->user, {message.data(), message.size()}, {});
        }

        return HAYLEN_RESULT_NOT_FOUND;
    }

    HaylenName internName(std::string_view name) {
        for (std::size_t index = 0; index < names.size(); ++index) {
            if (names[index] == name) {
                return static_cast<HaylenName>(index + 1);
            }
        }

        names.emplace_back(name);
        return static_cast<HaylenName>(names.size());
    }

    [[nodiscard]] const Service* find(std::string_view name) const {
        for (const Service& service : services) {
            if (service.name == name) {
                return &service;
            }
        }

        return nullptr;
    }

    // Tells whether a stage is the one of the fixed steps or a stage that the plugin adds inside it.
    [[nodiscard]] bool isFixed(std::string_view stage) const {
        const std::span declared(definition.declaredStages, definition.declaredStageCount);
        for (std::size_t depth = 0; depth <= declared.size(); ++depth) {
            if (stage == "haylen.stage.fixedUpdate") {
                return true;
            }

            const auto found = std::ranges::find_if(declared, [stage](const HaylenStageDeclaration& declaration) { return view(declaration.stage) == stage; });
            if (found == declared.end()) {
                return false;
            }

            stage = view(found->parent);
        }

        return false;
    }

    // Refuses a launch that would run nothing or that no process would run.
    void requireLaunchHook(std::string_view phase) const {
        const std::span hooks(definition.launchHooks, definition.launchHookCount);
        if (std::ranges::none_of(hooks, [phase](const HaylenLaunchHook& hook) { return view(hook.phase) == phase; })) {
            throw std::runtime_error(describe() + " adds no hook to the launch phase \"" + std::string(phase) + "\".");
        }

        if (std::ranges::find(kLaunchPhases, phase) == kLaunchPhases.end()) {
            throw std::runtime_error(describe() + " hooks the launch phase \"" + std::string(phase) + "\", which the process does not have.");
        }

        if (definition.scope != HAYLEN_PLUGIN_SCOPE_PROCESS) {
            throw std::runtime_error(describe() + " hooks the launch phase \"" + std::string(phase) + "\", which only plugins of the process hook.");
        }
    }

    void runLaunchHooks(std::string_view phase) {
        for (const HaylenLaunchHook& hook : std::span(definition.launchHooks, definition.launchHookCount)) {
            if (view(hook.phase) == phase) {
                Failure failure;
                check(hook.run(definition.self, &kernel, &failure.error), failure, std::string(phase));
            }
        }
    }

    // Hands the plugin its services and starts the part of the process of a plugin of that scope.
    void prepare() {
        resolveRequirements(false);
        resolveWrappers();
        if (definition.scope != HAYLEN_PLUGIN_SCOPE_PROCESS) {
            return;
        }

        clearEngineServices();

        if (definition.startProcess != nullptr) {
            Failure failure;
            check(definition.startProcess(definition.self, &kernel, &failure.error), failure, "startProcess");
        }

        processStarted = true;
    }

    // Hands the plugin the services of its scope, or those that a plugin of the process marks as services of the engine for its part of the engine.
    void resolveRequirements(bool ofEngine) {
        for (std::size_t index = 0; index < definition.requirementCount; ++index) {
            const HaylenServiceRequirement& requirement = definition.requirements[index];
            if (isOfEngine(requirement) != ofEngine) {
                continue;
            }

            const Service* provided = find(view(requirement.service));
            const bool optional = (requirement.flags & HAYLEN_REQUIREMENT_OPTIONAL) != 0;
            if (provided == nullptr && !optional) {
                throw std::runtime_error(describe() + " requires the service \"" + std::string(view(requirement.service)) + "\", which the test provides no object of. Hand it one with \"provide\".");
            }

            *requirement.resolved = provided != nullptr ? provided->object : HaylenObject{};
        }
    }

    // The services of the engine are empty while no part of the engine runs.
    void clearEngineServices() noexcept {
        for (std::size_t index = 0; index < definition.requirementCount; ++index) {
            if (isOfEngine(definition.requirements[index])) {
                *definition.requirements[index].resolved = {};
            }
        }
    }

    [[nodiscard]] bool isOfEngine(const HaylenServiceRequirement& requirement) const noexcept {
        return definition.scope == HAYLEN_PLUGIN_SCOPE_PROCESS && (requirement.flags & HAYLEN_REQUIREMENT_ENGINE) != 0;
    }

    void resolveWrappers() {
        for (std::size_t index = 0; index < definition.provisionCount; ++index) {
            const HaylenServiceProvision& provision = definition.provisions[index];
            if ((provision.flags & HAYLEN_PROVISION_WRAPS) == 0) {
                continue;
            }

            const Service* provided = find(view(provision.service));
            if (provided == nullptr) {
                throw std::runtime_error(describe() + " wraps the service \"" + std::string(view(provision.service)) + "\", which the test provides no object of. Hand it one with \"provide\".");
            }

            *provision.wrapped = provided->object;
        }
    }

    void check(HaylenResult result, const Failure& failure, const std::string& function) const {
        if (result == HAYLEN_RESULT_OK) {
            return;
        }

        const std::string reason = failure.message.empty() ? "." : ": " + failure.message;
        throw std::runtime_error(describe() + " failed in \"" + function + "\" with the code " + std::to_string(result) + reason);
    }

    [[nodiscard]] std::string describe() const {
        return "The plugin \"" + std::string(view(definition.id)) + "\"";
    }

    HaylenKernel kernel{};
    HaylenPluginDefinition definition{};
    std::vector<Service> services;
    std::vector<std::string> names;
    std::uint64_t frame = 0;
    std::size_t launchedPhases = 0;
    bool started = false;
    bool processStarted = false;
};

} // namespace haylen::test
