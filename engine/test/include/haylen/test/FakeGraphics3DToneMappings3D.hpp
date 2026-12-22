// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `4cad7d7af984a6c6bb6efe6fd181a71b12926fcc1d2a96a55cc05a68a0d176e3`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/ToneMappings3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics3d.ToneMappings3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphics3DToneMappings3D final : public haylen::graphics3d::ToneMappings3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, std::span<const std::byte> shader, HaylenOwner owner)> add;
        std::function<void(HaylenHandle toneMapping)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, std::span<const std::byte> shader, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, shader, owner);
        }
        return {};
    }

    void remove(HaylenHandle toneMapping) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(toneMapping);
        }
    }
};

} // namespace haylen::test
