// The command "haylen engine contract" generates this file from `engine/contract/conversation.json`, and the digest of the rest of the file is `4bb2c76ad962e9f50108cc9481d5fd200a8829e7a92e4474103798bf67dc1038`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/conversation/StepTypesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.conversation.StepTypes`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeConversationStepTypes final : public haylen::conversation::StepTypesProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view key, haylen::conversation::StepTypeClient type, HaylenOwner owner)> add;
        std::function<void(HaylenHandle type)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view key, haylen::conversation::StepTypeClient type, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(key, type, owner);
        }
        return {};
    }

    void remove(HaylenHandle type) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(type);
        }
    }
};

} // namespace haylen::test
