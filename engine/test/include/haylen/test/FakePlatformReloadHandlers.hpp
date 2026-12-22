// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `6cce41c0dd1aabe4fe9ded0dccbf60c7f1c5e28c5724665a47eb173be8b2bd6b`.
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

    [[nodiscard]] HaylenHandle add(std::string_view folder, std::string_view extension, haylen::platform::ReloadHandlerClient handler, HaylenOwner owner) override {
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
