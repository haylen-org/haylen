// The command "haylen engine contract" generates this file from `engine/contract/navigation3d.json`, and the digest of the rest of the file is `be7f571685cfa5dab4e18cd850224ee6c214c91faac86251882200c1a9ba20a7`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/navigation/Backends3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.navigation3d.Backends3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNavigation3DBackends3D final : public haylen::navigation3d::Backends3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::navigation3d::Backend3DClient backend, HaylenOwner owner)> add;
        std::function<void(HaylenHandle backend)> remove;
        std::function<haylen::navigation3d::Backend3DClient(std::string_view name)> find;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(haylen::navigation3d::Backend3DClient backend, HaylenOwner owner) override {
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

    [[nodiscard]] haylen::navigation3d::Backend3DClient find(std::string_view name) override {
        calls.emplace_back("find");
        if (answers.find) {
            return answers.find(name);
        }
        return {};
    }
};

} // namespace haylen::test
