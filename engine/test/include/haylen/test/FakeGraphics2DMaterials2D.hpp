// The command "haylen engine contract" generates this file from `engine/contract/graphics2d.json`, and the digest of the rest of the file is `32913fd1ff841d1942f0edec351b84bf7e704b8335eb012551370ee5efc36c86`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/Materials2DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics2d.Materials2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphics2DMaterials2D final : public haylen::graphics2d::Materials2DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::graphics2d::Materials2DClient::Options& options)> create;
        std::function<void(HaylenHandle material)> release;
        std::function<void(HaylenHandle material, std::string_view name, std::span<const float> values)> set;
        std::function<void(HaylenHandle material, std::string_view name, HaylenHandle texture)> setTexture;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::graphics2d::Materials2DClient::Options& options) override {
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

    void setTexture(HaylenHandle material, std::string_view name, HaylenHandle texture) override {
        calls.emplace_back("setTexture");
        if (answers.setTexture) {
            answers.setTexture(material, name, texture);
        }
    }
};

} // namespace haylen::test
