// The command "haylen engine contract" generates this file from `engine/contract/navigation2d.json`, and the digest of the rest of the file is `9c1ac428aac589eb7b8b31719d30fb61b105c5577260c48b385f835d90169866`.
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
        std::function<HaylenInstance(haylen::navigation2d::NavMesh2DClient mesh)> getInstance;
        std::function<HaylenInstance(haylen::navigation2d::Crowd2DClient crowd)> getCrowdInstance;
        std::function<haylen::navigation2d::NavMesh2DClient(haylen::navigation2d::NavMesh2DClient mesh, const haylen::navigation2d::NavigationCapabilities2D& capabilities)> fromBackend;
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

    [[nodiscard]] HaylenInstance getInstance(haylen::navigation2d::NavMesh2DClient mesh) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(mesh);
        }
        return {};
    }

    [[nodiscard]] HaylenInstance getCrowdInstance(haylen::navigation2d::Crowd2DClient crowd) override {
        calls.emplace_back("getCrowdInstance");
        if (answers.getCrowdInstance) {
            return answers.getCrowdInstance(crowd);
        }
        return {};
    }

    [[nodiscard]] haylen::navigation2d::NavMesh2DClient fromBackend(haylen::navigation2d::NavMesh2DClient mesh, const haylen::navigation2d::NavigationCapabilities2D& capabilities) override {
        calls.emplace_back("fromBackend");
        if (answers.fromBackend) {
            return answers.fromBackend(mesh, capabilities);
        }
        return {};
    }
};

} // namespace haylen::test
