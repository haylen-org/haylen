// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `c269cbc466da73e8cfd7f193a5b8a3d2866be2099c0ca9b215178af2378a0f98`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/SoftBodyShape3DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.physics3d.SoftBodyShape3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics3DSoftBodyShape3D final : public haylen::physics3d::SoftBodyShape3DProvider {
  public:
    struct Answers {
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
