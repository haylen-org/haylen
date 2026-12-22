// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `f5b3c3154d6e76180980724aae77f17681ffcd9bb59ee45439b6e9b0125157f7`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/WindowsMessagesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.WindowsMessages`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformWindowsMessages final : public haylen::platform::WindowsMessagesProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::platform::WindowsMessageHookClient hook, HaylenOwner owner)> add;
        std::function<void(HaylenHandle hook)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(haylen::platform::WindowsMessageHookClient hook, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(hook, owner);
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
