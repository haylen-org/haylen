// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `14e75551412aaa8b16a5eaca98fc94c79d8301347356d1600fec0fc21e6b869c`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/Materials3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics3d.Materials3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphics3DMaterials3D final : public haylen::graphics3d::Materials3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::graphics3d::Materials3DClient::Options& options)> create;
        std::function<void(HaylenHandle material)> release;
        std::function<void(HaylenHandle material, std::string_view name, std::span<const float> values)> set;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::graphics3d::Materials3DClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    void release(HaylenHandle material) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(material);
        }
    }

    void set(HaylenHandle material, std::string_view name, std::span<const float> values) override {
        calls.emplace_back("set");
        if (answers.set) {
            answers.set(material, name, values);
        }
    }
};

} // namespace haylen::test
