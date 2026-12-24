// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `51222b5afb513f1cfc8851468fcfebabc1b769effcc604cce9b1db7a64802a6c`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/Shapes3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.physics3d.Shapes3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics3DShapes3D final : public haylen::physics3d::Shapes3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::physics3d::Backend3DClient::ShapeSettings& options)> create;
        std::function<haylen::physics3d::Shape3DClient(HaylenHandle shape)> lend;
        std::function<void(HaylenHandle shape)> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::physics3d::Backend3DClient::ShapeSettings& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    [[nodiscard]] haylen::physics3d::Shape3DClient lend(HaylenHandle shape) override {
        calls.emplace_back("lend");
        if (answers.lend) {
            return answers.lend(shape);
        }
        return {};
    }

    void release(HaylenHandle shape) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(shape);
        }
    }
};

} // namespace haylen::test
