// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `12784b309cb5e43ea2b57c4769bab0263aa8284f1b7b793cdb8659e3051a8e72`.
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

    HaylenHandle add(std::string_view name, haylen::ai::BehaviorNodeClient entry, HaylenOwner owner) override {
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
