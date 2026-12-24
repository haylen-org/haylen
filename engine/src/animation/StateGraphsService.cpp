#include "animation/StateGraphsService.hpp"

#include <memory>
#include <utility>

#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"

namespace haylen::animation {

void StateGraphsService::start(core::Engine& owner) noexcept {
    graphs.start(owner);
}

void StateGraphsService::stop() {
    graphs.stop();
}

HaylenHandle StateGraphsService::create(HaylenOwner owner, const StateGraphsClient::Options& options) {
    // clang-format off
    std::shared_ptr<StateGraph> made = core::ContractError::asInvalidResult([&] {
        const core::Json document = core::JsonReader::parse(options.document, kDocument);
        return std::make_shared<StateGraph>(StateGraph::parse(core::JsonReader(document, kDocument)));
    });
    // clang-format on
    return graphs.add(std::move(made), owner);
}

void StateGraphsService::getStates(HaylenHandle graph, HaylenSink states) {
    const std::shared_ptr<const StateGraph> read = graphs.get(graph);
    for (const StateGraph::State& state : read->getStates()) {
        const HaylenAnimationStateGraphsState written = StateGraphsClient::State::toC({.name = state.name});
        states.write(states.user, &written);
    }
}

void StateGraphsService::getParameters(HaylenHandle graph, HaylenSink parameters) {
    const std::shared_ptr<const StateGraph> read = graphs.get(graph);
    for (const StateGraph::Parameter& parameter : read->getParameters()) {
        const HaylenAnimationStateGraphsParameter written = StateGraphsClient::Parameter::toC({.name = parameter.name, .kind = core::ContractEnums::convert<StateGraphsClient::Kind>(parameter.kind, "kind of a parameter")});
        parameters.write(parameters.user, &written);
    }
}

HaylenInstance StateGraphsService::getInstance(HaylenHandle graph) {
    return graphs.getInstance(graph);
}

HaylenHandle StateGraphsService::fromInstance(HaylenInstance instance, HaylenOwner owner) {
    return graphs.fromInstance(instance, owner);
}

void StateGraphsService::release(HaylenHandle graph) {
    graphs.release(graph);
}

} // namespace haylen::animation
