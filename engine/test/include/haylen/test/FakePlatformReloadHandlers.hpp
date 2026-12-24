// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `96009159c6e8c2187cb8b3f8bbd2a9ee64a4fad8aa47304be581641c1302a8fb`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/ReloadHandlersProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.ReloadHandlers`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformReloadHandlers final : public haylen::platform::ReloadHandlersProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view folder, std::string_view extension, haylen::platform::ReloadHandlerClient handler, HaylenOwner owner)> add;
        std::function<void(HaylenHandle handler)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(std::string_view folder, std::string_view extension, haylen::platform::ReloadHandlerClient handler, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(folder, extension, handler, owner);
        }
        return {};
    }

    void remove(HaylenHandle handler) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(handler);
        }
    }
};

} // namespace haylen::test
