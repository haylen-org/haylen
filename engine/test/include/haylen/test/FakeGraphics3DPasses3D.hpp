// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `f5de4f8841347fc629d90ecd6ab0776d8cdc18bf1fcd0066872d29140189cbcf`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/Passes3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics3d.Passes3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphics3DPasses3D final : public haylen::graphics3d::Passes3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, const haylen::graphics3d::Passes3DClient::Options& options, HaylenOwner owner)> add;
        std::function<void(HaylenHandle pass)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, const haylen::graphics3d::Passes3DClient::Options& options, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, options, owner);
        }
        return {};
    }

    void remove(HaylenHandle pass) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(pass);
        }
    }
};

} // namespace haylen::test
