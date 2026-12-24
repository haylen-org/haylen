// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `18db6ce51d07659b207b6f6fd40af8c8baa463f26f7abd0a99a99d9c24409503`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/nodes/PrefabsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.nodes.Prefabs`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNodesPrefabs final : public haylen::nodes::PrefabsProvider {
  public:
    struct Answers {
        std::function<std::uint64_t(std::uint64_t tree, const haylen::nodes::PrefabsClient::Instance& instance)> instantiate;
        std::function<HaylenHandle(std::uint64_t tree, const haylen::nodes::PrefabsClient::Instance& instance, HaylenOwner owner, HaylenCallback built)> instantiateAsync;
        std::function<void(HaylenHandle build)> cancel;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::uint64_t instantiate(std::uint64_t tree, const haylen::nodes::PrefabsClient::Instance& instance) override {
        calls.emplace_back("instantiate");
        if (answers.instantiate) {
            return answers.instantiate(tree, instance);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle instantiateAsync(std::uint64_t tree, const haylen::nodes::PrefabsClient::Instance& instance, HaylenOwner owner, HaylenCallback built) override {
        calls.emplace_back("instantiateAsync");
        if (answers.instantiateAsync) {
            return answers.instantiateAsync(tree, instance, owner, built);
        }
        haylen::core::ContractCallback(built).release();
        return {};
    }

    void cancel(HaylenHandle build) override {
        calls.emplace_back("cancel");
        if (answers.cancel) {
            answers.cancel(build);
        }
    }
};

} // namespace haylen::test
