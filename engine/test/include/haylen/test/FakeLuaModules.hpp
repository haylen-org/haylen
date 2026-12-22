// The command "haylen engine contract" generates this file from `engine/contract/lua.json`, and the digest of the rest of the file is `1c4c8160088798c9e6f7b9d36613a53785e9d304726a67b15d00290415420ee5`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/lua/ModulesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.lua.Modules`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeLuaModules final : public haylen::lua::ModulesProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::lua::ModuleClient module, HaylenOwner owner)> add;
        std::function<HaylenHandle(std::string_view name, haylen::lua::ModuleClient module, HaylenOwner owner)> replace;
        std::function<void(HaylenHandle module)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::lua::ModuleClient module, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, module, owner);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle replace(std::string_view name, haylen::lua::ModuleClient module, HaylenOwner owner) override {
        calls.emplace_back("replace");
        if (answers.replace) {
            return answers.replace(name, module, owner);
        }
        return {};
    }

    void remove(HaylenHandle module) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(module);
        }
    }
};

} // namespace haylen::test
