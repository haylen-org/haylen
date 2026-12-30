#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "core/kernel/StageRunner.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/PluginsClient.hpp"

namespace haylen::core {

class Frames;
class ServiceRegistry;

// Runs the plugins of one scope, the process or an engine: it registers their services with the wrappers stacked, starts each plugin after the providers of what it requires with those providers written into its requirements, runs the hooks of the started plugins, and stops them in reverse order. The scope of an engine also runs the parts of the engine of the plugins of the process, each one after the plugins of the engine that provide what the part requires and otherwise before them.
class PluginScope final {
  public:
    using Stage = StageRunner::Stage;

    class Member final {
      public:
        [[nodiscard]] std::string_view getId() const noexcept {
            return entry->id;
        }
        [[nodiscard]] Plugin* getFace() const noexcept {
            return entry->face.get();
        }
        [[nodiscard]] bool isStarted() const noexcept {
            return started;
        }

      private:
        friend class PluginScope;

        PluginSet::Entry* entry = nullptr;
        bool started = false;
        bool inherited = false;
    };

    // Registers the services of a checked set in the registry of the scope. The set outlives the scope and everything that may still hold a callback of its plugins, since its end releases them. The scope of an engine receives the scope of the process, whose plugins started already.
    PluginScope(PluginSet& set, ServiceRegistry& registry, PluginScope* process);
    ~PluginScope();
    PluginScope(const PluginScope&) = delete;
    PluginScope& operator=(const PluginScope&) = delete;

    [[nodiscard]] std::vector<Member>& getMembers() noexcept {
        return members;
    }
    [[nodiscard]] const std::vector<Member>& getMembers() const noexcept {
        return members;
    }
    [[nodiscard]] PluginsClient::Info describe(const Member& member) const noexcept;

    [[nodiscard]] const PluginSet& getSet() const noexcept {
        return set;
    }

    // The plugins of the scope that started, whose parts of the engine an engine starts.
    [[nodiscard]] std::vector<PluginSet::Entry*> getStartedEntries() const;
    [[nodiscard]] std::vector<std::string_view> getConfigSections() const;

    // Starts the part of the engine of a plugin, whose hooks run from then on. Throws the failure of the plugin.
    void start(Member& member);
    void stop(Member& member);

    // Starts a plugin of the process with its requirements written. Throws the failure of the plugin.
    void startProcess(Member& member);
    void stopProcess(Member& member);

    // Runs the hooks of a launch phase of the started plugins of the process, until one of them asks to end the process.
    void runLaunch(Kernel::Phase phase, const std::optional<Kernel::Exit>& exit);

    // Runs the hooks of the started plugins in a stage of the frame, with the stages that plugins add inside it in their places.
    void runStage(Stage stage, HaylenStageContext context);

    // The order of the hooks of the scope, where the hooks that plugins add while the app runs join it.
    [[nodiscard]] StageRunner& getRunner() noexcept {
        return *runner;
    }

    // Names each stage whose hooks run in the markers of the frames, which the scope of an engine moves.
    void setMarkers(Frames* value) noexcept {
        markers = value;
    }

  private:
    void runSteps(std::size_t stage, HaylenStageContext context);
    void runAdded(HaylenHandle handle, const HaylenStageContext& context) const;
    void addServices();
    void resolve(const Member& member) const;
    static void clearEngineServices(const Member& member);
    static void check(const Member& member, HaylenResult result, ContractGuard::Collector& collector, std::string_view step);

    PluginSet& set;
    ServiceRegistry& registry;
    const HaylenKernel& kernel;
    std::vector<Member> members;
    std::vector<StageRunner::Participant> participants;
    std::unique_ptr<StageRunner> runner;
    Frames* markers = nullptr;
};

} // namespace haylen::core
