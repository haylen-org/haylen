// The command "haylen engine contract" generates this file from `engine/contract/procedural3d.json`, and the digest of the rest of the file is `71bc0862d35ecf0a8df0bc12a64f82c16b0bbf90f01eea346a01e1231ce41efd`.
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

    [[nodiscard]] HaylenHandle add(haylen::procedural3d::Boolean3DClient boolean, HaylenOwner owner) override {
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
