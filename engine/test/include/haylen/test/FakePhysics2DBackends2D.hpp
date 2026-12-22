// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `7909a64ba02c0cb1487a0c5aaf7be20c68559140b38508502973c7f11b9d750c`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/Backends2DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.physics2d.Backends2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics2DBackends2D final : public haylen::physics2d::Backends2DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::physics2d::Backend2DClient backend, HaylenOwner owner)> add;
        std::function<void(HaylenHandle backend)> remove;
        std::function<haylen::physics2d::Backend2DClient(std::string_view name)> find;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(haylen::physics2d::Backend2DClient backend, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(backend, owner);
        }
        return {};
    }

    void remove(HaylenHandle backend) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(backend);
        }
    }

    [[nodiscard]] haylen::physics2d::Backend2DClient find(std::string_view name) override {
        calls.emplace_back("find");
        if (answers.find) {
            return answers.find(name);
        }
        return {};
    }
};

} // namespace haylen::test
