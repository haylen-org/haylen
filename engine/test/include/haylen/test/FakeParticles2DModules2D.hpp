// The command "haylen engine contract" generates this file from `engine/contract/particles2d.json`, and the digest of the rest of the file is `34bfb1af98209dc4053d792a367bf5e24245d2f4b325ded5d32e123075de6b2f`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/particles/Modules2DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.particles2d.Modules2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeParticles2DModules2D final : public haylen::particles2d::Modules2DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::particles2d::Module2DClient module, HaylenOwner owner)> add;
        std::function<void(HaylenHandle module)> remove;
        std::function<haylen::particles2d::Module2DClient(std::string_view name)> find;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::particles2d::Module2DClient module, HaylenOwner owner) override {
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

    [[nodiscard]] haylen::particles2d::Module2DClient find(std::string_view name) override {
        calls.emplace_back("find");
        if (answers.find) {
            return answers.find(name);
        }
        return {};
    }
};

} // namespace haylen::test
