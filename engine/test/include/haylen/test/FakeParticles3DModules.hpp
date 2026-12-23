// The command "haylen engine contract" generates this file from `engine/contract/particles3d.json`, and the digest of the rest of the file is `f217b96b5765d4615df514bc13f89cbe7d548a35dd53e655aa6f54de9cc35def`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/particles/ModulesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.particles3d.Modules`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeParticles3DModules final : public haylen::particles3d::ModulesProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::particles3d::ModuleClient module, HaylenOwner owner)> add;
        std::function<void(HaylenHandle module)> remove;
        std::function<haylen::particles3d::ModuleClient(std::string_view name)> find;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::particles3d::ModuleClient module, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, module, owner);
        }
        return {};
    }

    void remove(HaylenHandle module) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(module);
        }
    }

    [[nodiscard]] haylen::particles3d::ModuleClient find(std::string_view name) override {
        calls.emplace_back("find");
        if (answers.find) {
            return answers.find(name);
        }
        return {};
    }
};

} // namespace haylen::test
