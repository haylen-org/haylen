// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `a18b5f18973bec2fa971aafe3616acc1a139a5b6f4cb19c13df8f079afb1fecc`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/ScreenOpenersProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.ScreenOpeners`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformScreenOpeners final : public haylen::platform::ScreenOpenersProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view plugin, std::string_view screen, haylen::platform::ScreenOpenerClient opener, HaylenOwner owner)> add;
        std::function<void(HaylenHandle opener)> remove;
        std::function<haylen::platform::ScreenOpenerClient(std::string_view plugin, std::string_view screen)> find;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view plugin, std::string_view screen, haylen::platform::ScreenOpenerClient opener, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(plugin, screen, opener, owner);
        }
        return {};
    }

    void remove(HaylenHandle opener) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(opener);
        }
    }

    [[nodiscard]] haylen::platform::ScreenOpenerClient find(std::string_view plugin, std::string_view screen) noexcept override {
        calls.emplace_back("find");
        if (answers.find) {
            return answers.find(plugin, screen);
        }
        return {};
    }
};

} // namespace haylen::test
