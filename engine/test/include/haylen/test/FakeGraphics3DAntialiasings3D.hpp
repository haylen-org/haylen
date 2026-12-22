// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `438a7f625101978f64a5a3252f4eba11e700dc479a9d5012a824a5f58b2ca104`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/Antialiasings3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics3d.Antialiasings3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphics3DAntialiasings3D final : public haylen::graphics3d::Antialiasings3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::graphics3d::Antialiasing3DClient method, HaylenOwner owner)> add;
        std::function<void(HaylenHandle method)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::graphics3d::Antialiasing3DClient method, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, method, owner);
        }
        return {};
    }

    void remove(HaylenHandle method) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(method);
        }
    }
};

} // namespace haylen::test
