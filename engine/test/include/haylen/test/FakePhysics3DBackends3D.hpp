// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `1e0851aac691396d5a5fa2c646ef5ff094a789e32196310def625c05de844c62`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/Backends3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.physics3d.Backends3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics3DBackends3D final : public haylen::physics3d::Backends3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::physics3d::Backend3DClient backend, HaylenOwner owner)> add;
        std::function<void(HaylenHandle backend)> remove;
        std::function<haylen::physics3d::Backend3DClient(std::string_view name)> find;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(haylen::physics3d::Backend3DClient backend, HaylenOwner owner) override {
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

    [[nodiscard]] haylen::physics3d::Backend3DClient find(std::string_view name) override {
        calls.emplace_back("find");
        if (answers.find) {
            return answers.find(name);
        }
        return {};
    }
};

} // namespace haylen::test
