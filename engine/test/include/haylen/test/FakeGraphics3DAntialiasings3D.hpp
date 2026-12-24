// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `e1442e9e4e681981ec4dd15fb5369d62fe3727d89884e524a2878031a6b6e3cc`.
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

    HaylenHandle add(std::string_view name, haylen::graphics3d::Antialiasing3DClient method, HaylenOwner owner) override {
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
