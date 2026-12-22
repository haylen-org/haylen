// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `3ff6bc1bd0d4220f20e5037cdef5cc8b8f5361bc17860a478ae6f6bf16cbc90d`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ai/BehaviorNodesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.ai.BehaviorNodes`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAiBehaviorNodes final : public haylen::ai::BehaviorNodesProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::ai::BehaviorNodeClient entry, HaylenOwner owner)> add;
        std::function<void(HaylenHandle entry)> remove;
        std::function<haylen::ai::BehaviorNodeClient(std::string_view name)> find;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::ai::BehaviorNodeClient entry, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, entry, owner);
        }
        return {};
    }

    void remove(HaylenHandle entry) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(entry);
        }
    }

    [[nodiscard]] haylen::ai::BehaviorNodeClient find(std::string_view name) override {
        calls.emplace_back("find");
        if (answers.find) {
            return answers.find(name);
        }
        return {};
    }
};

} // namespace haylen::test
