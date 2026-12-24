// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `e9f460e0c5d8f66d9c40901eea7a8c182c6718bfb99ad282799100d8d24ee933`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/CameraControl3DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.graphics3d.CameraControl3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphics3DCameraControl3D final : public haylen::graphics3d::CameraControl3DProvider {
  public:
    struct Answers {
        std::function<std::uint64_t(const haylen::graphics3d::CameraControl3DClient::Pose& pose, const haylen::graphics3d::CameraControl3DClient::Options& options)> create;
        std::function<void(std::uint64_t control, const haylen::graphics3d::CameraControl3DClient::Pose& pose)> attach;
        std::function<void(std::uint64_t control, haylen::math::DVec3 offset)> shiftOrigin;
        std::function<haylen::graphics3d::CameraControl3DClient::Pose(std::uint64_t control, const haylen::graphics3d::CameraControl3DClient::Pose& pose, const haylen::graphics3d::CameraControl3DClient::Input& input, float deltaTime)> update;
        std::function<void(std::uint64_t control)> destroy;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::uint64_t create(const haylen::graphics3d::CameraControl3DClient::Pose& pose, const haylen::graphics3d::CameraControl3DClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(pose, options);
        }
        return {};
    }

    void attach(std::uint64_t control, const haylen::graphics3d::CameraControl3DClient::Pose& pose) override {
        calls.emplace_back("attach");
        if (answers.attach) {
            answers.attach(control, pose);
        }
    }

    void shiftOrigin(std::uint64_t control, haylen::math::DVec3 offset) override {
        calls.emplace_back("shiftOrigin");
        if (answers.shiftOrigin) {
            answers.shiftOrigin(control, offset);
        }
    }

    [[nodiscard]] haylen::graphics3d::CameraControl3DClient::Pose update(std::uint64_t control, const haylen::graphics3d::CameraControl3DClient::Pose& pose, const haylen::graphics3d::CameraControl3DClient::Input& input, float deltaTime) override {
        calls.emplace_back("update");
        if (answers.update) {
            return answers.update(control, pose, input, deltaTime);
        }
        return {};
    }

    void destroy(std::uint64_t control) noexcept override {
        calls.emplace_back("destroy");
        if (answers.destroy) {
            answers.destroy(control);
            return;
        }
        haylen::graphics3d::CameraControl3DProvider::destroy(control);
    }
};

} // namespace haylen::test
