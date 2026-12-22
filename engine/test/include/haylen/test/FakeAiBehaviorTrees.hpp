// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `b37da4503dd716e1016c415b975ac560b7d9d442074eb0a8a5ce573e011b3f59`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ai/BehaviorTreesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.ai.BehaviorTrees`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAiBehaviorTrees final : public haylen::ai::BehaviorTreesProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::ai::BehaviorTreesClient::Options& options)> create;
        std::function<void(HaylenHandle tree)> release;
        std::function<haylen::ai::BehaviorStatus(HaylenHandle tree, float deltaSeconds)> tick;
        std::function<void(HaylenHandle tree)> reset;
        std::function<haylen::core::Variant(HaylenHandle tree, std::string_view key)> getValue;
        std::function<void(HaylenHandle tree, std::string_view key, const haylen::core::Variant& value)> setValue;
        std::function<haylen::ai::BehaviorStatus(std::uint64_t node, std::uint32_t index, float deltaSeconds)> tickChild;
        std::function<void(std::uint64_t node, std::uint32_t index)> resetChild;
        std::function<haylen::core::Variant(std::uint64_t node, std::string_view key)> getNodeValue;
        std::function<void(std::uint64_t node, std::string_view key, const haylen::core::Variant& value)> setNodeValue;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::ai::BehaviorTreesClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    void release(HaylenHandle tree) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(tree);
        }
    }

    [[nodiscard]] haylen::ai::BehaviorStatus tick(HaylenHandle tree, float deltaSeconds) override {
        calls.emplace_back("tick");
        if (answers.tick) {
            return answers.tick(tree, deltaSeconds);
        }
        return {};
    }

    void reset(HaylenHandle tree) override {
        calls.emplace_back("reset");
        if (answers.reset) {
            answers.reset(tree);
        }
    }

    [[nodiscard]] const haylen::core::Variant& getValue(HaylenHandle tree, std::string_view key) override {
        calls.emplace_back("getValue");
        getValueResult = answers.getValue ? answers.getValue(tree, key) : haylen::core::Variant();
        return getValueResult;
    }

    void setValue(HaylenHandle tree, std::string_view key, const haylen::core::Variant& value) override {
        calls.emplace_back("setValue");
        if (answers.setValue) {
            answers.setValue(tree, key, value);
        }
    }

    [[nodiscard]] haylen::ai::BehaviorStatus tickChild(std::uint64_t node, std::uint32_t index, float deltaSeconds) override {
        calls.emplace_back("tickChild");
        if (answers.tickChild) {
            return answers.tickChild(node, index, deltaSeconds);
        }
        return {};
    }

    void resetChild(std::uint64_t node, std::uint32_t index) override {
        calls.emplace_back("resetChild");
        if (answers.resetChild) {
            answers.resetChild(node, index);
        }
    }

    [[nodiscard]] const haylen::core::Variant& getNodeValue(std::uint64_t node, std::string_view key) override {
        calls.emplace_back("getNodeValue");
        getNodeValueResult = answers.getNodeValue ? answers.getNodeValue(node, key) : haylen::core::Variant();
        return getNodeValueResult;
    }

    void setNodeValue(std::uint64_t node, std::string_view key, const haylen::core::Variant& value) override {
        calls.emplace_back("setNodeValue");
        if (answers.setNodeValue) {
            answers.setNodeValue(node, key, value);
        }
    }

  private:
    haylen::core::Variant getValueResult;
    haylen::core::Variant getNodeValueResult;
};

} // namespace haylen::test
