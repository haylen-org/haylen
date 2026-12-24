// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `a840c3f102d39df0a5d5b271998e015d54994808964119c2b6f382e285592025`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/animation/StateGraphsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.animation.StateGraphs`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAnimationStateGraphs final : public haylen::animation::StateGraphsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::animation::StateGraphsClient::Options& options)> create;
        std::function<void(HaylenHandle graph, HaylenSink states)> getStates;
        std::function<void(HaylenHandle graph, HaylenSink parameters)> getParameters;
        std::function<HaylenInstance(HaylenHandle graph)> getInstance;
        std::function<HaylenHandle(HaylenInstance instance, HaylenOwner owner)> fromInstance;
        std::function<void(HaylenHandle graph)> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::animation::StateGraphsClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    void getStates(HaylenHandle graph, HaylenSink states) override {
        calls.emplace_back("getStates");
        if (answers.getStates) {
            answers.getStates(graph, states);
        }
    }

    void getParameters(HaylenHandle graph, HaylenSink parameters) override {
        calls.emplace_back("getParameters");
        if (answers.getParameters) {
            answers.getParameters(graph, parameters);
        }
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle graph) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(graph);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override {
        calls.emplace_back("fromInstance");
        if (answers.fromInstance) {
            return answers.fromInstance(instance, owner);
        }
        return {};
    }

    void release(HaylenHandle graph) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(graph);
        }
    }
};

} // namespace haylen::test
