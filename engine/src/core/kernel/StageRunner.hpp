#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/Stages.hpp"

namespace haylen::core {

// Orders the hooks of the stages of the frame and of the launch phases of the process among the plugins of one scope: each hook runs after the hooks of the plugins that its `after` names and before those of the plugins that its `before` names, and otherwise in the order the plugins start. A stage that a plugin adds runs as one step of its parent stage, ordered by its own `before` and `after`, and holds the hooks that plugins give it. Throws `PluginSet::Error` for a hook of a stage that no plugin adds, a stage added twice and an order that contradicts itself.
class StageRunner final {
  public:
    // The stages of the frame, in the order they run.
    enum class Stage : std::uint8_t {
        Platform,
        Input,
        PreUpdate,
        FixedUpdate,
        Update,
        LateUpdate,
        PrepareRender,
        Render,
        Ui,
        Overlay,
        EndFrame,
    };

    static constexpr std::size_t kStageCount = 11;
    static constexpr std::array<std::string_view, kStageCount> kStageNames{Stages::kPlatform, Stages::kInput, Stages::kPreUpdate, Stages::kFixedUpdate, Stages::kUpdate, Stages::kLateUpdate, Stages::kPrepareRender, Stages::kRender, Stages::kUi, Stages::kOverlay, Stages::kEndFrame};
    static constexpr std::array<std::string_view, 3> kPhaseNames{PluginDefinition::kEarly, PluginDefinition::kPlatform, PluginDefinition::kReady};

    // A plugin of the scope, in the order the scope starts it.
    struct Participant {
        std::string_view id;
        const HaylenPluginDefinition* definition = nullptr;
    };

    // One step of a stage in its order: a hook of a plugin, or a stage that a plugin added, whose steps run in its place.
    struct Step {
        std::size_t participant = 0;
        const HaylenStageHook* hook = nullptr;
        std::size_t stage = 0;
    };

    // A stage with its steps in order, the stages of the frame first and the stages that plugins add after them.
    struct StagePlan {
        std::string name;
        HaylenName interned = 0;
        std::vector<Step> steps;
    };

    // A hook of a launch phase in its order.
    struct LaunchStep {
        std::size_t participant = 0;
        const HaylenLaunchHook* hook = nullptr;
    };

    explicit StageRunner(std::span<const Participant> participants);

    [[nodiscard]] const StagePlan& getStage(Stage stage) const noexcept {
        return stages[static_cast<std::size_t>(stage)];
    }
    [[nodiscard]] const StagePlan& getStage(std::size_t index) const noexcept {
        return stages[index];
    }
    [[nodiscard]] const std::vector<LaunchStep>& getLaunch(std::size_t phase) const noexcept {
        return phases[phase];
    }

    // The place of a stage by its name, or nothing for a stage that the frame does not have.
    [[nodiscard]] std::optional<std::size_t> find(std::string_view name) const noexcept;

  private:
    // What the order sorts: a hook, a stage that a plugin adds, or a hook of a launch phase, with the plugin it belongs to and its `before` and `after`.
    struct Node {
        std::size_t participant = 0;
        std::size_t sequence = 0;
        HaylenNames before{};
        HaylenNames after{};
        const HaylenStageHook* hook = nullptr;
        std::size_t stage = 0;
        const HaylenLaunchHook* launch = nullptr;
    };

    void addStages();
    void checkHooks() const;
    void planStage(std::size_t index);
    void planPhases();
    [[nodiscard]] std::vector<Node> sort(std::vector<Node> nodes, std::string_view place) const;
    [[nodiscard]] bool precedes(const Node& first, const Node& second) const noexcept;
    [[nodiscard]] static bool names(HaylenNames list, std::string_view id) noexcept;
    [[nodiscard]] static std::string_view getText(HaylenString text) noexcept;

    std::span<const Participant> participants;
    std::vector<StagePlan> stages;

    // The plugin and the parent of each stage that a plugin adds, by the place of the stage.
    std::vector<const HaylenStageDeclaration*> declarations;
    std::vector<std::size_t> declarers;
    std::array<std::vector<LaunchStep>, kPhaseNames.size()> phases;
};

} // namespace haylen::core
