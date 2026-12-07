#pragma once

#include <cstdint>
#include <deque>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"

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

    // The stages of the frame that the hooks of the engine run in.
    static constexpr std::string_view kPreUpdate = "haylen.stage.preUpdate";
    static constexpr std::string_view kFixedUpdate = "haylen.stage.fixedUpdate";
    static constexpr std::string_view kUpdate = "haylen.stage.update";
    static constexpr std::string_view kLateUpdate = "haylen.stage.lateUpdate";
    static constexpr std::string_view kRender = "haylen.stage.render";
    static constexpr std::string_view kUi = "haylen.stage.ui";
    static constexpr std::string_view kOverlay = "haylen.stage.overlay";
    static constexpr std::string_view kEndFrame = "haylen.stage.endFrame";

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

    // Stands in front of the provider of a service, which the host writes into `wrapped` before the plugin starts, so the object changes a detail and forwards the rest.
    void wrap(std::string_view service, HaylenObject object, HaylenObject& wrapped, Order order = {});

    // Uses a service, whose provider the host writes into `resolved` before the plugin starts.
    void require(std::string_view service, HaylenObject& resolved, Need need = Need::Required);

    // Reads the section of `haylen.json` with this name, which the engine then keeps for the plugin instead of refusing it.
    void readSection(std::string_view section);

    void hook(std::string_view stage, StageRun run, Order order = {});

    // Hooks a method of a plugin of C++ to a stage, which receives the engine and the context of the stage, such as `definition.hook<&MyPlugin::update>(PluginDefinition::kUpdate)`.
    template <auto Method> void hook(std::string_view stage, Order order = {});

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
    std::deque<LaunchHook> launchHooks;
    std::vector<HaylenServiceProvision> builtProvisions;
    std::vector<HaylenServiceRequirement> builtRequirements;
    std::vector<HaylenStageHook> builtStageHooks;
    std::vector<HaylenLaunchHook> builtLaunchHooks;
    HaylenPluginDefinition definition{};
};

} // namespace haylen::core
