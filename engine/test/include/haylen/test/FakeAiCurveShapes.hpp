// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `b18d48ee0a36197ad2b4d7e1fda1c8946d52ce71723848fd7296473ac0352105`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ai/CurveShapesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.ai.CurveShapes`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAiCurveShapes final : public haylen::ai::CurveShapesProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::ai::CurveShapeClient entry, HaylenOwner owner)> add;
        std::function<void(HaylenHandle entry)> remove;
        std::function<haylen::ai::CurveShapeClient(std::string_view name)> find;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::ai::CurveShapeClient entry, HaylenOwner owner) override {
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

    [[nodiscard]] haylen::ai::CurveShapeClient find(std::string_view name) override {
        calls.emplace_back("find");
        if (answers.find) {
            return answers.find(name);
        }
        return {};
    }
};

} // namespace haylen::test
