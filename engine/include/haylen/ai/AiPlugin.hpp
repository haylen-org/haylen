#pragma once

#include <memory>
#include <string_view>
#include <vector>

#include "haylen/ai/BehaviorNodeClient.hpp"
#include "haylen/ai/BehaviorNodesProvider.hpp"
#include "haylen/ai/BehaviorTree.hpp"
#include "haylen/ai/CurveShapeClient.hpp"
#include "haylen/ai/CurveShapesProvider.hpp"
#include "haylen/ai/ResponseCurve.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::core {
template <typename Provider, typename Client> class NamedRegistry;
} // namespace haylen::core

namespace haylen::ai {

class BehaviorTreesService;
class InfluenceMapsService;
class PerceptionsService;
class StateMachinesService;
class UtilitySelectorsService;

// The built-in plugin `haylen.ai`, which keeps the kinds of behavior nodes of `haylen.ai.BehaviorNodes` and the shapes of response curves of `haylen.ai.CurveShapes` that plugins add by name, and provides the behavior trees, state machines, utility selectors, influence maps and perceptions of agents of its services to plugins of every language.
class AiPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.ai.Ai";

    AiPlugin();
    ~AiPlugin() override;

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    // Describes a node of the kind of behavior node that a plugin added under the name, with the options that the kind reads. Throws `std::invalid_argument` for a name that no plugin added, and a tree that ticks the node after the kind left its registry fails.
    [[nodiscard]] BehaviorTree::Node describeNode(std::string_view name, core::Variant options, std::vector<BehaviorTree::Node> children) const;

    // Whether a plugin added a shape of response curves under the name.
    [[nodiscard]] bool hasCurveShape(std::string_view name) const;
    // Finds the function of the shape of response curves that a plugin added under the name, for a curve of the shape `added`, which fails once the shape left its registry. Throws `core::ContractError` with `HAYLEN_RESULT_NOT_FOUND` for a name that no plugin added.
    [[nodiscard]] ResponseCurve::AddedShape findCurveShape(std::string_view name) const;

  private:
    std::unique_ptr<core::NamedRegistry<BehaviorNodesProvider, BehaviorNodeClient>> behaviorNodes;
    std::unique_ptr<core::NamedRegistry<CurveShapesProvider, CurveShapeClient>> curveShapes;
    std::unique_ptr<BehaviorTreesService> trees;
    std::unique_ptr<StateMachinesService> machines;
    std::unique_ptr<UtilitySelectorsService> selectors;
    std::unique_ptr<InfluenceMapsService> maps;
    std::unique_ptr<PerceptionsService> perceptions;
    HaylenObject lifetimesObject{};
};

} // namespace haylen::ai
