// The command "haylen engine contract" generates this file from `engine/contract/navigation2d.json`, and the digest of the rest of the file is `148f1b308434f9bf7bd0060ee03c37010356f92b562b665c8d59ae55701013d7`.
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
        std::function<haylen::navigation2d::NavMesh2DClient(std::uint64_t tree, std::string_view name)> find;
        std::function<haylen::navigation2d::Crowd2DClient(std::uint64_t tree, std::string_view name)> findCrowd;
        std::function<haylen::navigation2d::NavMesh2DClient(HaylenInstance instance)> fromInstance;
        std::function<haylen::navigation2d::Crowd2DClient(HaylenInstance instance)> crowdFromInstance;
        std::function<HaylenInstance(haylen::navigation2d::NavMesh2DClient mesh)> getInstance;
        std::function<HaylenInstance(haylen::navigation2d::Crowd2DClient crowd)> getCrowdInstance;
        std::function<haylen::navigation2d::NavMesh2DClient(haylen::navigation2d::NavMesh2DClient mesh, const haylen::navigation2d::NavigationCapabilities2D& capabilities)> fromBackend;
        std::function<void(std::uint64_t tree, std::string_view name, haylen::navigation2d::NavMesh2DClient mesh, const haylen::navigation2d::Crowd2DClient::Options& options)> setMesh;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::navigation2d::NavMesh2DClient find(std::uint64_t tree, std::string_view name) override {
        calls.emplace_back("find");
        if (answers.find) {
            return answers.find(tree, name);
        }
        return {};
    }

    [[nodiscard]] haylen::navigation2d::Crowd2DClient findCrowd(std::uint64_t tree, std::string_view name) override {
        calls.emplace_back("findCrowd");
        if (answers.findCrowd) {
            return answers.findCrowd(tree, name);
        }
        return {};
    }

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

    void setMesh(std::uint64_t tree, std::string_view name, haylen::navigation2d::NavMesh2DClient mesh, const haylen::navigation2d::Crowd2DClient::Options& options) override {
        calls.emplace_back("setMesh");
        if (answers.setMesh) {
            answers.setMesh(tree, name, mesh, options);
        }
    }
};

} // namespace haylen::test
