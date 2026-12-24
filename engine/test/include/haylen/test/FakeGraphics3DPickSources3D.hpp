// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `76a23bd2313e60eb5af89e1a78892fe788c7cb08743d09a9f1b59cd0419a6d12`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/PickSources3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics3d.PickSources3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphics3DPickSources3D final : public haylen::graphics3d::PickSources3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::graphics3d::PickSource3DClient source, HaylenOwner owner)> add;
        std::function<void(HaylenHandle source)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(std::string_view name, haylen::graphics3d::PickSource3DClient source, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, source, owner);
        }
        return {};
    }

    void remove(HaylenHandle source) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(source);
        }
    }
};

} // namespace haylen::test
