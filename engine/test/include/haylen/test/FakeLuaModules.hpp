// The command "haylen engine contract" generates this file from `engine/contract/lua.json`, and the digest of the rest of the file is `17287cf0f4f8a625a04a096d5b52e9fce363874eba68a3e872ea9abaff5482b3`.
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

    HaylenHandle add(std::string_view name, haylen::lua::ModuleClient module, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, module, owner);
        }
        return {};
    }

    HaylenHandle replace(std::string_view name, haylen::lua::ModuleClient module, HaylenOwner owner) override {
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
