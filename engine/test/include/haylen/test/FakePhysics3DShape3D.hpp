// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `0d622aa2b386a2597c374023e903920552f3e39798828d13f9006844c4a695af`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/Shape3DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.physics3d.Shape3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics3DShape3D final : public haylen::physics3d::Shape3DProvider {
  public:
    struct Answers {
        std::function<haylen::physics3d::Shape3DClient::Facts()> getFacts;
        std::function<void(HaylenSink corners)> readTriangles;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::physics3d::Shape3DClient::Facts getFacts() noexcept override {
        calls.emplace_back("getFacts");
        if (answers.getFacts) {
            return answers.getFacts();
        }
        return {};
    }

    void readTriangles(HaylenSink corners) noexcept override {
        calls.emplace_back("readTriangles");
        if (answers.readTriangles) {
            answers.readTriangles(corners);
        }
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
