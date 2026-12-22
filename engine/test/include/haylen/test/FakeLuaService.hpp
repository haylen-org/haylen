// The command "haylen engine contract" generates this file from `engine/contract/lua.json`, and the digest of the rest of the file is `6e871e6e924615575edfae7d95b64fc3c80de68918a1e9cd1dc15f0254bf888f`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/lua/ServiceProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.lua.Service`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeLuaService final : public haylen::lua::ServiceProvider {
  public:
    struct Answers {
        std::function<HaylenInstance()> getInstance;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenInstance getInstance() noexcept override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance();
        }
        return {};
    }
};

} // namespace haylen::test
