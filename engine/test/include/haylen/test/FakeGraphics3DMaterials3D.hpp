// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `e6b324d1ab53fe2f57d85a2b79a3b4df8defbc392de1dd0c14a192000990ac6f`.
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
        std::function<haylen::graphics3d::Materials3DClient::Options()> getDefaults;
        std::function<void(HaylenHandle material, const haylen::graphics3d::Materials3DClient::Options& options)> setOptions;
        std::function<void(HaylenHandle material, std::string_view name, std::span<const float> values)> set;
        std::function<void(HaylenHandle material, std::string_view name, HaylenHandle texture)> setTexture;
        std::function<HaylenInstance(HaylenHandle material)> getInstance;
        std::function<HaylenHandle(HaylenInstance instance, HaylenOwner owner)> fromInstance;
        std::function<void(HaylenHandle material)> release;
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

    [[nodiscard]] haylen::graphics3d::Materials3DClient::Options getDefaults() noexcept override {
        calls.emplace_back("getDefaults");
        if (answers.getDefaults) {
            return answers.getDefaults();
        }
        return {};
    }

    void setOptions(HaylenHandle material, const haylen::graphics3d::Materials3DClient::Options& options) override {
        calls.emplace_back("setOptions");
        if (answers.setOptions) {
            answers.setOptions(material, options);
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

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle material) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(material);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override {
        calls.emplace_back("fromInstance");
        if (answers.fromInstance) {
            return answers.fromInstance(instance, owner);
        }
        return {};
    }

    void release(HaylenHandle material) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(material);
        }
    }
};

} // namespace haylen::test
