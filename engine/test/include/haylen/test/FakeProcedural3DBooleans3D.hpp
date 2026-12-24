// The command "haylen engine contract" generates this file from `engine/contract/procedural3d.json`, and the digest of the rest of the file is `222dd82761a2485de826d07bbaf236d6b48747d3155175877398c99cfa2be2b7`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/procedural/Booleans3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.procedural3d.Booleans3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeProcedural3DBooleans3D final : public haylen::procedural3d::Booleans3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::procedural3d::Boolean3DClient boolean, HaylenOwner owner)> add;
        std::function<void(HaylenHandle boolean)> remove;
        std::function<haylen::procedural3d::Boolean3DClient()> getLatest;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(haylen::procedural3d::Boolean3DClient boolean, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(boolean, owner);
        }
        return {};
    }

    void remove(HaylenHandle boolean) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(boolean);
        }
    }

    [[nodiscard]] haylen::procedural3d::Boolean3DClient getLatest() override {
        calls.emplace_back("getLatest");
        if (answers.getLatest) {
            return answers.getLatest();
        }
        return {};
    }
};

} // namespace haylen::test
