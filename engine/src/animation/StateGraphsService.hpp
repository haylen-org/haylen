#pragma once

#include "core/SharedEntries.hpp"
#include "haylen/animation/StateGraph.hpp"
#include "haylen/animation/StateGraphsClient.hpp"
#include "haylen/animation/StateGraphsProvider.hpp"
#include "haylen/contract/HaylenContract.h"

namespace haylen::core {
class Engine;
}

namespace haylen::animation {

// The provider of `haylen.animation.StateGraphs`, which makes the state graphs of plugins and keeps them by their handles until they are released or their owners end.
class StateGraphsService final : public StateGraphsProvider {
  public:
    // Takes the engine, whose kernel holds the owners of the handles, once the plugin starts.
    void start(core::Engine& owner) noexcept;
    void stop();

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const StateGraphsClient::Options& options) override;
    void getStates(HaylenHandle graph, HaylenSink states) override;
    void getParameters(HaylenHandle graph, HaylenSink parameters) override;
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle graph) override;
    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override;
    void release(HaylenHandle graph) override;

  private:
    // The name of a description in the sentences of its mistakes.
    static constexpr const char* kDocument = "StateGraphs.create";

    core::SharedEntries<StateGraph> graphs{"state graph"};
};

} // namespace haylen::animation
