// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `77b3ef909f0621df2b5f8d4ab0595df27c5b2577f7ff7a418a74e2d60b6c6830`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/debug/WindowsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.debug.Windows`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeDebugWindows final : public haylen::debug::WindowsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::debug::WindowClient window, HaylenOwner owner)> add;
        std::function<void(HaylenHandle window)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(haylen::debug::WindowClient window, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(window, owner);
        }
        return {};
    }

    void remove(HaylenHandle window) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(window);
        }
    }
};

} // namespace haylen::test
