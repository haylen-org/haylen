// The command "haylen engine contract" generates this file from `engine/contract/navigation2d.json`, and the digest of the rest of the file is `7788cc50ec3a327b3da5258e5f5ac7419c69618d435d1bd4cc217d9354b71a90`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/navigation/Backends2DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.navigation2d.Backends2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNavigation2DBackends2D final : public haylen::navigation2d::Backends2DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::navigation2d::Backend2DClient backend, HaylenOwner owner)> add;
        std::function<void(HaylenHandle backend)> remove;
        std::function<haylen::navigation2d::Backend2DClient(std::string_view name)> find;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(haylen::navigation2d::Backend2DClient backend, HaylenOwner owner) override {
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

    [[nodiscard]] haylen::navigation2d::Backend2DClient find(std::string_view name) override {
        calls.emplace_back("find");
        if (answers.find) {
            return answers.find(name);
        }
        return {};
    }
};

} // namespace haylen::test
