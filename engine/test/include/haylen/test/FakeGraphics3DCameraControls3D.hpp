// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `ed6feae6e3a1428f641492d53f48b0c505c5503a53cc053182d829c838a3dd0f`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/CameraControls3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics3d.CameraControls3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphics3DCameraControls3D final : public haylen::graphics3d::CameraControls3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::graphics3d::CameraControl3DClient control, HaylenOwner owner)> add;
        std::function<void(HaylenHandle control)> remove;
        std::function<haylen::graphics3d::CameraControl3DClient(std::string_view name)> find;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::graphics3d::CameraControl3DClient control, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, control, owner);
        }
        return {};
    }

    void remove(HaylenHandle control) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(control);
        }
    }

    [[nodiscard]] haylen::graphics3d::CameraControl3DClient find(std::string_view name) override {
        calls.emplace_back("find");
        if (answers.find) {
            return answers.find(name);
        }
        return {};
    }
};

} // namespace haylen::test
