#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/PluginsClient.hpp"

namespace haylen::core {

class ServiceRegistry;

// Runs the plugins of one scope, the process or an engine: it registers their services with the wrappers stacked, starts each plugin after the providers of what it requires with those providers written into its requirements, runs the hooks of the started plugins, and stops them in reverse order. The scope of an engine also runs the parts of the engine of the plugins of the process, first.
class PluginScope final {
  public:
    // The stages of the frame that the hooks of plugins run in, in the order of `PluginDefinition`.
    enum class Stage : std::uint8_t {
        PreUpdate,
        FixedUpdate,
        Update,
        LateUpdate,
        Render,
        Ui,
        Overlay,
        EndFrame,
    };

    static constexpr std::size_t kStageCount = 8;
    static constexpr std::array<std::string_view, kStageCount> kStageNames{PluginDefinition::kPreUpdate, PluginDefinition::kFixedUpdate, PluginDefinition::kUpdate, PluginDefinition::kLateUpdate, PluginDefinition::kRender, PluginDefinition::kUi, PluginDefinition::kOverlay, PluginDefinition::kEndFrame};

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

    // Takes a checked set and registers its services in the registry of the scope. The scope of an engine receives the scope of the process, whose plugins started already.
    PluginScope(PluginSet set, ServiceRegistry& registry, PluginScope* process);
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
    [[nodiscard]] std::vector<std::string_view> getConfigSections() const;

    // Starts the part of the engine of a plugin and adds its hooks to the stages. Throws the failure of the plugin.
    void start(Member& member);
    void stop(Member& member);

    // Starts a plugin of the process with its requirements written. Throws the failure of the plugin.
    void startProcess(Member& member);
    void stopProcess(Member& member);

    // Runs the hooks of a launch phase of the started plugins of the process, until one of them asks to end the process.
    void runLaunch(std::string_view phase, const std::optional<Kernel::Exit>& exit);

    void runStage(Stage stage, HaylenStageContext context);

  private:
    struct Hook {
        HaylenResult (*run)(void* self, const HaylenStageContext* context, HaylenError* error) = nullptr;
        Member* member = nullptr;
    };

    void registerServices();
    void resolve(const Member& member) const;
    static void check(const Member& member, HaylenResult result, ContractGuard::Collector& collector, std::string_view step);

    PluginSet set;
    ServiceRegistry& registry;
    const HaylenKernel& kernel;
    std::vector<Member> members;
    std::array<std::vector<Hook>, kStageCount> hooks;
    std::array<HaylenName, kStageCount> stageNames{};
};

} // namespace haylen::core
