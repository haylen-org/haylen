// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `21e06514966c7f0741f5aabe639d92e918158759f017ef8592079fcf1a6dc04b`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/StageHooksProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.core.StageHooks`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeCoreStageHooks final : public haylen::core::StageHooksProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view stage, const haylen::core::StageHooksClient::Placement& placement, haylen::core::StageHookClient hook, HaylenOwner owner)> add;
        std::function<void(HaylenHandle hook)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(std::string_view stage, const haylen::core::StageHooksClient::Placement& placement, haylen::core::StageHookClient hook, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(stage, placement, hook, owner);
        }
        return {};
    }

    void remove(HaylenHandle hook) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(hook);
        }
    }
};

} // namespace haylen::test
