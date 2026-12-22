// The command "haylen engine contract" generates this file from `engine/contract/conversation.json`, and the digest of the rest of the file is `d3fab5edd33c99db02e09ba52082a857aee7b27a6209f4fef8ce11a8883f4598`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/conversation/FunctionsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.conversation.Functions`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeConversationFunctions final : public haylen::conversation::FunctionsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::conversation::FunctionClient function, HaylenOwner owner)> add;
        std::function<void(HaylenHandle function)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::conversation::FunctionClient function, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, function, owner);
        }
        return {};
    }

    void remove(HaylenHandle function) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(function);
        }
    }
};

} // namespace haylen::test
