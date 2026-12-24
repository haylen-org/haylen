// The command "haylen engine contract" generates this file from `engine/contract/navigation2d.json`, and the digest of the rest of the file is `7b147ba4a7023af912f25f0ce32f31c89b3111ce5bc144a333ea7151ffee991b`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/navigation/NavMeshes2DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.navigation2d.NavMeshes2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNavigation2DNavMeshes2D final : public haylen::navigation2d::NavMeshes2DProvider {
  public:
    struct Answers {
        std::function<haylen::navigation2d::NavMesh2DClient(HaylenInstance instance)> fromInstance;
        std::function<haylen::navigation2d::Crowd2DClient(HaylenInstance instance)> crowdFromInstance;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::navigation2d::NavMesh2DClient fromInstance(HaylenInstance instance) override {
        calls.emplace_back("fromInstance");
        if (answers.fromInstance) {
            return answers.fromInstance(instance);
        }
        return {};
    }

    [[nodiscard]] haylen::navigation2d::Crowd2DClient crowdFromInstance(HaylenInstance instance) override {
        calls.emplace_back("crowdFromInstance");
        if (answers.crowdFromInstance) {
            return answers.crowdFromInstance(instance);
        }
        return {};
    }
};

} // namespace haylen::test
