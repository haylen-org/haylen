#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/StageHookClient.hpp"

namespace haylen::core {

// Orders the hooks of the stages of the frame and of the launch phases of the process among the plugins of one scope: each hook runs after the hooks of the plugins that its `after` names and before those of the plugins that its `before` names, and otherwise in the order the plugins start, so a hook that an order needs earlier runs just ahead of the hook that needs it and every other hook keeps its place. A stage that a plugin adds runs as one step of its parent stage, ordered by its own `before` and `after`, and holds the hooks that plugins give it. The hooks that plugins add while the app runs through `haylen.core.StageHooks` join the same order by their own `before` and `after` alone, and otherwise run after the other hooks of their plugin, or after every hook of the stage for a plugin outside the scope, in the order they were added, and a stage takes its new order when it next runs, so a stage that runs never changes under its own run. Throws `PluginSet::Error` for a hook of a stage that no plugin adds, a stage added twice and an order that contradicts itself.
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
    static constexpr std::size_t kPhaseCount = 3;

    // A plugin of the scope, in the order the scope starts it.
    struct Participant {
        std::string_view id;
        const HaylenPluginDefinition* definition = nullptr;
    };

    // One step of a stage in its order: a hook of a plugin, a hook added while the app runs, named by its handle in `haylen.core.StageHooks`, or a stage that a plugin added, whose steps run in its place.
    struct Step {
        std::size_t participant = 0;
        const HaylenStageHook* hook = nullptr;
        HaylenHandle added = 0;
        std::size_t stage = 0;
    };

    // A hook that a plugin adds while the app runs, with the id of its plugin and its order.
    struct AddedHook {
        HaylenHandle handle = 0;
        StageHookClient hook;
        std::size_t stage = 0;
        std::string plugin;
        std::vector<std::string> before;
        std::vector<std::string> after;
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
    [[nodiscard]] const std::vector<LaunchStep>& getLaunch(Kernel::Phase phase) const noexcept {
        return phases[static_cast<std::size_t>(phase)];
    }

    // The place of a stage by its name, or nothing for a stage that the frame does not have.
    [[nodiscard]] std::optional<std::size_t> find(std::string_view name) const noexcept;

    // Places a hook that a plugin adds while the app runs, which its stage runs from its next run on. Throws `PluginSet::Error` for an order that contradicts the other hooks of the stage, and keeps nothing of the hook then.
    void addHook(AddedHook added);

    // Takes a hook that a plugin added out of the order of its stage from its next run on.
    void removeHook(HaylenHandle handle);

    // Returns the hook that a plugin added under the handle, or null for a hook that left, also while its stage runs.
    [[nodiscard]] const AddedHook* findHook(HaylenHandle handle) const noexcept;

    // Gives a stage the order that the hooks added or removed since its last run make. Only a change allocates.
    void refresh(std::size_t stage);

  private:
    // What the order sorts: a hook, a hook added while the app runs, a stage that a plugin adds, or a hook of a launch phase, with the id of the plugin it belongs to and its `before` and `after`.
    struct Node {
        std::size_t participant = 0;
        std::string_view id;
        std::size_t sequence = 0;
        HaylenNames before{};
        HaylenNames after{};
        const HaylenStageHook* hook = nullptr;
        const AddedHook* added = nullptr;
        std::size_t stage = 0;
        const HaylenLaunchHook* launch = nullptr;
    };

    void addStages();
    void checkHooks() const;
    [[nodiscard]] std::vector<Step> planStage(std::size_t index) const;
    void planPhases();
    // The state of one sort: the marks of the nodes that it placed or visits, the path of the visits that a contradiction names and the nodes in their order.
    struct Sorting {
        enum class Mark : std::uint8_t {
            Waiting,
            Visiting,
            Placed,
        };

        const std::vector<Node>& nodes;
        std::string_view place;
        std::vector<Mark> marks;
        std::vector<std::size_t> path;
        std::vector<Node> sorted;
    };

    [[nodiscard]] static std::vector<Node> sort(std::vector<Node> nodes, std::string_view place);
    static void visit(Sorting& sorting, std::size_t index);
    [[nodiscard]] static bool precedes(const Node& first, const Node& second) noexcept;
    [[nodiscard]] static bool names(const Node& node, bool before, std::string_view id) noexcept;
    [[nodiscard]] static bool names(HaylenNames list, std::string_view id) noexcept;
    [[nodiscard]] static std::string_view getText(HaylenString text) noexcept;

    std::span<const Participant> participants;
    std::vector<StagePlan> stages;

    // The plugin and the parent of each stage that a plugin adds, by the place of the stage.
    std::vector<const HaylenStageDeclaration*> declarations;
    std::vector<std::size_t> declarers;
    std::array<std::vector<LaunchStep>, kPhaseCount> phases;

    // The hooks added while the app runs, in the order they were added, and the order of each stage that waits for its next run.
    std::vector<std::unique_ptr<AddedHook>> addedHooks;
    std::vector<std::optional<std::vector<Step>>> pending;
};

} // namespace haylen::core
