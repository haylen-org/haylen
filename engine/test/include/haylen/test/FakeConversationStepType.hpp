// The command "haylen engine contract" generates this file from `engine/contract/conversation.json`, and the digest of the rest of the file is `3bd114c55e7843c221ef2fc56e3228c3ae4123b4014bc3f9a782b00fddb12920`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/conversation/StepTypeProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.conversation.StepType`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeConversationStepType final : public haylen::conversation::StepTypeProvider {
  public:
    struct Answers {
        std::function<haylen::core::Variant(const haylen::core::Variant& arguments, const haylen::core::Variant& variables)> run;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] const haylen::core::Variant& run(const haylen::core::Variant& arguments, const haylen::core::Variant& variables) override {
        calls.emplace_back("run");
        runResult = answers.run ? answers.run(arguments, variables) : haylen::core::Variant();
        return runResult;
    }

  private:
    haylen::core::Variant runResult;
};

} // namespace haylen::test
