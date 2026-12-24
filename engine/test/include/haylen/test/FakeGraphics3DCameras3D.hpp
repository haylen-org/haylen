// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `964a278fc6c7881e5b058bbb1e765c86466b03e5defbffed424db6763e02af07`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/Cameras3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics3d.Cameras3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphics3DCameras3D final : public haylen::graphics3d::Cameras3DProvider {
  public:
    struct Answers {
        std::function<haylen::graphics3d::Cameras3DClient::Options()> getDefaults;
        std::function<HaylenHandle(HaylenOwner owner, const haylen::graphics3d::Cameras3DClient::Options& options)> create;
        std::function<void(HaylenHandle camera, const haylen::graphics3d::Cameras3DClient::Options& options)> setOptions;
        std::function<void(HaylenHandle camera, haylen::math::Vec3 position, haylen::math::Quat rotation)> setPose;
        std::function<void(HaylenHandle camera)> cut;
        std::function<HaylenInstance(HaylenHandle camera)> getInstance;
        std::function<HaylenHandle(HaylenInstance instance, HaylenOwner owner)> fromInstance;
        std::function<void(HaylenHandle camera)> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::graphics3d::Cameras3DClient::Options getDefaults() override {
        calls.emplace_back("getDefaults");
        if (answers.getDefaults) {
            return answers.getDefaults();
        }
        return {};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::graphics3d::Cameras3DClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    void setOptions(HaylenHandle camera, const haylen::graphics3d::Cameras3DClient::Options& options) override {
        calls.emplace_back("setOptions");
        if (answers.setOptions) {
            answers.setOptions(camera, options);
        }
    }

    void setPose(HaylenHandle camera, haylen::math::Vec3 position, haylen::math::Quat rotation) override {
        calls.emplace_back("setPose");
        if (answers.setPose) {
            answers.setPose(camera, position, rotation);
        }
    }

    void cut(HaylenHandle camera) override {
        calls.emplace_back("cut");
        if (answers.cut) {
            answers.cut(camera);
        }
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle camera) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(camera);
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

    void release(HaylenHandle camera) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(camera);
        }
    }
};

} // namespace haylen::test
