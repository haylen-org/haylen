// The command "haylen engine contract" generates this file from `engine/contract/conversation.json`, and the digest of the rest of the file is `9ea3fb62e9d0cfcc685423dca8f6e96010d92bc8c74c6e8a534ae502d3ca8030`.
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

    HaylenHandle add(std::string_view name, haylen::conversation::FunctionClient function, HaylenOwner owner) override {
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
