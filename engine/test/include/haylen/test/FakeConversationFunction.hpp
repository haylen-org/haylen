// The command "haylen engine contract" generates this file from `engine/contract/conversation.json`, and the digest of the rest of the file is `a3d335d94fb2a88bc187026aa2ce59009378f54ebe5f16d3276b5987351b236f`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/conversation/FunctionProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.conversation.Function`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeConversationFunction final : public haylen::conversation::FunctionProvider {
  public:
    struct Answers {
        std::function<haylen::core::Variant(const haylen::core::Variant& arguments)> call;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] const haylen::core::Variant& call(const haylen::core::Variant& arguments) override {
        calls.emplace_back("call");
        callResult = answers.call ? answers.call(arguments) : haylen::core::Variant();
        return callResult;
    }

  private:
    haylen::core::Variant callResult;
};

} // namespace haylen::test
