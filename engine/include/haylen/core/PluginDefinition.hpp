#pragma once

#include <array>
#include <cstdint>
#include <deque>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Stages.hpp"

namespace haylen::core {

// Builds the definition of a plugin of C++, which keeps every text and list that the definition points to for as long as it lives. The plugin fills it in its `Plugin::define`, and the plugin set reads the result through `build`.
class PluginDefinition final {
  public:
    enum class Scope : std::uint8_t {
        Engine,
        Process,
    };

    // Whether the plugin set may leave a required service without a provider, which leaves its object empty.
    enum class Need : std::uint8_t {
        Required,
        Optional,
    };

    // Where a hook or a wrapper stands among those of other plugins, by the ids of those plugins.
    struct Order {
        std::vector<std::string> before;
        std::vector<std::string> after;
    };

    // The lifecycle of the plugin, which the face of C++ fills with its own functions.
    struct Entries {
        void* self = nullptr;
        HaylenResult (*start)(void* self, const HaylenKernel* kernel, HaylenError* error) = nullptr;
        void (*stop)(void* self) = nullptr;
        HaylenResult (*startProcess)(void* self, const HaylenKernel* kernel, HaylenError* error) = nullptr;
        void (*stopProcess)(void* self) = nullptr;
    };

    using StageRun = HaylenResult (*)(void* self, const HaylenStageContext* context, HaylenError* error);
    using LaunchRun = HaylenResult (*)(void* self, const HaylenKernel* kernel, HaylenError* error);

    // The launch phases of the process, in the order they run.
    static constexpr std::string_view kEarly = "haylen.launch.early";
    static constexpr std::string_view kPlatform = "haylen.launch.platform";
    static constexpr std::string_view kReady = "haylen.launch.ready";

    PluginDefinition() = default;
    PluginDefinition(const PluginDefinition&) = delete;
    PluginDefinition& operator=(const PluginDefinition&) = delete;

    void setId(std::string_view value);
    void setName(std::string_view value);
    void setVersion(std::string_view value);
    void setScope(Scope value) noexcept;
    void setEntries(const Entries& value) noexcept;

    void provide(std::string_view service, HaylenObject object);

    // Provides the object of a class of C++ as the source-only service that the class names in `kService`, which only plugins built from the source of the engine find, with `Engine::getService`.
    template <typename T> void provide(T& object) {
        provide(T::kService, {nullptr, &object}, HAYLEN_PROVISION_SOURCE_ONLY);
    }

    // Stands in front of the provider of a service with a provider of the C++ layer, such as `definition.wrap<core::LogProvider>(*this)`, which changes a detail and forwards the rest through its `getInner`. A function that may be left out and that the class does not override reaches the provider inside by itself, so a function that the service gains later passes through every wrapper.
    template <typename Provider> void wrap(Provider& provider, Order order = {}) {
        wrap(decltype(provider.getClient())::kName, provider.getObject(), provider.getInnerObject(), std::move(order));
    }

    // Stands in front of the provider of a service with an object whose table a plugin fills by hand, and the host writes the object inside it into `wrapped` before the plugin starts.
    void wrap(std::string_view service, HaylenObject object, HaylenObject& wrapped, Order order = {});

    // Uses a service, whose provider the host writes into `resolved` before the plugin starts.
    void require(std::string_view service, HaylenObject& resolved, Need need = Need::Required);

    // Uses a service of each engine in the part of the engine of a plugin of the process, such as a registry that its `start` adds to. Every engine writes its provider into `resolved` before that `start`, which runs after the start of the provider, and the object is empty while no engine runs.
    void requireOfEngine(std::string_view service, HaylenObject& resolved, Need need = Need::Required);

    // Reads a section of `haylen.json` of a part of the engine that the plugin is or takes the place of, such as `physics2d`, which the engine then keeps for it instead of refusing it. What a plugin of the app takes for itself are the settings of its entry in `plugins`.
    void readSection(std::string_view section);

    // Hooks a function to a stage of the frame, such as `core::Stages::kUpdate`, or to a stage that a plugin of the set adds. The hooks of a stage run after the hooks of the plugins that `after` names and before those of the plugins that `before` names, and otherwise in the order the plugins start.
    void hook(std::string_view stage, StageRun run, Order order = {});

    // Hooks a method of a plugin of C++ to a stage, which receives the engine and the context of the stage, such as `definition.hook<&MyPlugin::update>(core::Stages::kUpdate)`.
    template <auto Method> void hook(std::string_view stage, Order order = {});

    // Adds a stage to the frame, which runs inside the stage `parent` in the place that `order` gives it among the hooks of that stage, with the hooks that plugins give it by its name, such as `physics3d.step` inside `core::Stages::kFixedUpdate`.
    void addStage(std::string_view stage, std::string_view parent, Order order = {});

    void hookLaunch(std::string_view phase, LaunchRun run, Order order = {});

    // Hooks a method of a plugin of C++ to a launch phase, which receives the kernel of the process.
    template <auto Method> void hookLaunch(std::string_view phase, Order order = {});

    [[nodiscard]] std::string_view getId() const noexcept {
        return id;
    }

    // Returns the definition that the plugin set reads, whose pointers stay valid while this object lives and nothing is added.
    [[nodiscard]] const HaylenPluginDefinition& build();

  private:
    struct Provision {
        std::string service;
        HaylenObject object{};
        std::uint32_t flags = 0;
        HaylenObject* wrapped = nullptr;
        std::vector<HaylenString> before{};
        std::vector<HaylenString> after{};
    };

    struct Requirement {
        std::string service;
        std::uint32_t flags = 0;
        HaylenObject* resolved = nullptr;
    };

    struct StageHook {
        std::string stage;
        StageRun run = nullptr;
        std::vector<HaylenString> before;
        std::vector<HaylenString> after;
    };

    struct DeclaredStage {
        std::string stage;
        std::string parent;
        std::vector<HaylenString> before;
        std::vector<HaylenString> after;
    };

    struct LaunchHook {
        std::string phase;
        LaunchRun run = nullptr;
        std::vector<HaylenString> before;
        std::vector<HaylenString> after;
    };

    void provide(std::string_view service, HaylenObject object, std::uint32_t flags);
    [[nodiscard]] HaylenString keep(std::string_view text);
    [[nodiscard]] std::vector<HaylenString> keep(const std::vector<std::string>& values);
    [[nodiscard]] static HaylenNames toNames(const std::vector<HaylenString>& names) noexcept;

    std::string id;
    std::string name;
    std::string version;
    Scope scope = Scope::Engine;
    Entries entries;
    std::deque<std::string> texts;
    std::deque<Provision> provisions;
    std::deque<Requirement> requirements;
    std::vector<HaylenString> sections;
    std::deque<StageHook> stageHooks;
    std::deque<DeclaredStage> declaredStages;
    std::deque<LaunchHook> launchHooks;
    std::vector<HaylenServiceProvision> builtProvisions;
    std::vector<HaylenServiceRequirement> builtRequirements;
    std::vector<HaylenStageHook> builtStageHooks;
    std::vector<HaylenStageDeclaration> builtDeclaredStages;
    std::vector<HaylenLaunchHook> builtLaunchHooks;
    HaylenPluginDefinition definition{};
};

template <> struct EnumNames<haylen::core::PluginDefinition::Scope> : EnumTable<haylen::core::PluginDefinition::Scope> {
    static constexpr std::array<Entry, 2> kNames{{{"engine", Value::Engine}, {"process", Value::Process}}};
};

} // namespace haylen::core
