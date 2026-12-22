#include "haylen/ai/AiPlugin.hpp"

#include <format>
#include <stdexcept>
#include <string>
#include <utility>

#include "ai/BehaviorTreesService.hpp"
#include "ai/InfluenceMapsService.hpp"
#include "ai/PerceptionsService.hpp"
#include "ai/PluginBehavior.hpp"
#include "ai/StateMachinesService.hpp"
#include "ai/UtilitySelectorsService.hpp"
#include "haylen/ai/BehaviorNodesClient.hpp"
#include "haylen/ai/BehaviorTreesClient.hpp"
#include "haylen/ai/CurveShapesClient.hpp"
#include "haylen/ai/InfluenceMapsClient.hpp"
#include "haylen/ai/PerceptionsClient.hpp"
#include "haylen/ai/StateMachinesClient.hpp"
#include "haylen/ai/UtilitySelectorsClient.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/NamedRegistry.hpp"

namespace haylen::ai {

AiPlugin::AiPlugin() : behaviorNodes(std::make_unique<core::NamedRegistry<BehaviorNodesProvider, BehaviorNodeClient>>("kind of behavior node", "combat.attack", BehaviorNodesClient::kName)), curveShapes(std::make_unique<core::NamedRegistry<CurveShapesProvider, CurveShapeClient>>("shape of response curves", "ballistics.arc", CurveShapesClient::kName)), trees(std::make_unique<BehaviorTreesService>(*this)), machines(std::make_unique<StateMachinesService>()), selectors(std::make_unique<UtilitySelectorsService>(*this)), maps(std::make_unique<InfluenceMapsService>()), perceptions(std::make_unique<PerceptionsService>()) {}

AiPlugin::~AiPlugin() = default;

void AiPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.ai");
    definition.setName("AI");
    definition.provide(*this);
    definition.provide(BehaviorNodesClient::kName, behaviorNodes->getObject());
    definition.provide(CurveShapesClient::kName, curveShapes->getObject());
    definition.provide(BehaviorTreesClient::kName, trees->getObject());
    definition.provide(StateMachinesClient::kName, machines->getObject());
    definition.provide(UtilitySelectorsClient::kName, selectors->getObject());
    definition.provide(InfluenceMapsClient::kName, maps->getObject());
    definition.provide(PerceptionsClient::kName, perceptions->getObject());
    definition.require(core::LifetimesClient::kName, lifetimesObject);
}

void AiPlugin::start(core::Engine& engine) {
    const core::LifetimesClient lifetimes(lifetimesObject);
    behaviorNodes->start(lifetimes);
    curveShapes->start(lifetimes);
    trees->start(engine);
    machines->start(engine);
    selectors->start(engine);
    maps->start(engine);
    perceptions->start(engine);
}

void AiPlugin::stop(core::Engine&) {
    curveShapes->stop();
    behaviorNodes->stop();
}

BehaviorTree::Node AiPlugin::describeNode(std::string_view name, core::Variant options, std::vector<BehaviorTree::Node> children) const {
    if (!behaviorNodes->contains(name)) {
        throw std::invalid_argument(std::format("No kind of behavior node is named \"{}\". Add the plugin that adds it to the app.", name));
    }

    const auto entry = behaviorNodes->resolve(name);
    PluginBehavior::Kind kind{.name = std::string(name), .client = entry.client, .lifetime = entry.lifetime};
    BehaviorTreesService& service = *trees;
    // clang-format off
    BehaviorTree::BehaviorFactory factory = [kind = std::move(kind), settings = std::move(options), &service] {
        return std::make_unique<PluginBehavior>(kind, settings, service);
    };
    // clang-format on
    return BehaviorTree::added(std::move(factory), std::move(children));
}

bool AiPlugin::hasCurveShape(std::string_view name) const {
    return curveShapes->contains(name);
}

ResponseCurve::AddedShape AiPlugin::findCurveShape(std::string_view name) const {
    const auto entry = curveShapes->resolve(name);
    // clang-format off
    return [shapeName = std::string(name), client = entry.client, lifetime = entry.lifetime](float input, const ResponseCurve& curve) {
        if (lifetime.isEnded()) {
            throw std::logic_error(std::format("The shape of response curves \"{}\" left its registry while a curve still scored with it. Remove a shape once the selectors that score with it ended.", shapeName));
        }

        return client.evaluate(input, {.slope = curve.slope, .exponent = curve.exponent, .shift = curve.shift, .offset = curve.offset, .next = nullptr});
    };
    // clang-format on
}

} // namespace haylen::ai
