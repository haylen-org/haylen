// The command "haylen engine contract" generates this file from `engine/contract/lua.json`, and the digest of the rest of the file is `c23e81e0b5d55042fc184352135ba7aca3d49c21ee67cb5497e96c63fe91f41f`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/lua/AutoloadProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.lua.Autoload`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeLuaAutoload final : public haylen::lua::AutoloadProvider {
  public:
    struct Answers {
        std::function<std::string_view()> getModule;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::string_view getModule() noexcept override {
        calls.emplace_back("getModule");
        if (answers.getModule) {
            return answers.getModule();
        }
        return {};
    }
};

} // namespace haylen::test
