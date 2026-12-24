// The command "haylen engine contract" generates this file from `engine/contract/lua.json`, and the digest of the rest of the file is `1068b8c7232b89bfea425aca86b89748b163f93c8fd2600da1c3548cd78d8d92`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/lua/AutoloadsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.lua.Autoloads`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeLuaAutoloads final : public haylen::lua::AutoloadsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::lua::AutoloadClient autoload, HaylenOwner owner)> add;
        std::function<void(HaylenHandle autoload)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(haylen::lua::AutoloadClient autoload, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(autoload, owner);
        }
        return {};
    }

    void remove(HaylenHandle autoload) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(autoload);
        }
    }
};

} // namespace haylen::test
