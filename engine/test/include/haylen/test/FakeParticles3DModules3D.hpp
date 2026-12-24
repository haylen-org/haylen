// The command "haylen engine contract" generates this file from `engine/contract/particles3d.json`, and the digest of the rest of the file is `9e01798a21ff1f73851f174a2c8759dc0736a52a74fdca4cdc59a4bbdcf0cf84`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/particles/Modules3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.particles3d.Modules3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeParticles3DModules3D final : public haylen::particles3d::Modules3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::particles3d::Module3DClient module, HaylenOwner owner)> add;
        std::function<void(HaylenHandle module)> remove;
        std::function<haylen::particles3d::Module3DClient(std::string_view name)> find;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(std::string_view name, haylen::particles3d::Module3DClient module, HaylenOwner owner) override {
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

    [[nodiscard]] haylen::particles3d::Module3DClient find(std::string_view name) override {
        calls.emplace_back("find");
        if (answers.find) {
            return answers.find(name);
        }
        return {};
    }
};

} // namespace haylen::test
