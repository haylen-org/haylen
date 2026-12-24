// The command "haylen engine contract" generates this file from `engine/contract/navigation3d.json`, and the digest of the rest of the file is `143d18b8b9f29e8477b9af5120d3048d65a147b40ac0a29ef5f297f68cc04f43`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/navigation/NavMeshes3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.navigation3d.NavMeshes3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNavigation3DNavMeshes3D final : public haylen::navigation3d::NavMeshes3DProvider {
  public:
    struct Answers {
        std::function<haylen::navigation3d::NavMesh3DClient(std::uint64_t tree, std::string_view name)> find;
        std::function<haylen::navigation3d::Crowd3DClient(std::uint64_t tree, std::string_view name)> findCrowd;
        std::function<haylen::math::DVec3(std::uint64_t tree, std::string_view name)> getOrigin;
        std::function<haylen::navigation3d::NavMesh3DClient(HaylenInstance instance)> fromInstance;
        std::function<haylen::navigation3d::Crowd3DClient(HaylenInstance instance)> crowdFromInstance;
        std::function<HaylenInstance(haylen::navigation3d::NavMesh3DClient mesh)> getInstance;
        std::function<HaylenInstance(haylen::navigation3d::Crowd3DClient crowd)> getCrowdInstance;
        std::function<haylen::navigation3d::NavMesh3DClient(haylen::navigation3d::NavMesh3DClient mesh)> fromBackend;
        std::function<void(std::uint64_t tree, std::string_view name, haylen::navigation3d::NavMesh3DClient mesh, const haylen::navigation3d::Crowd3DClient::Options& options, haylen::math::DVec3 origin)> setMesh;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::navigation3d::NavMesh3DClient find(std::uint64_t tree, std::string_view name) override {
        calls.emplace_back("find");
        if (answers.find) {
            return answers.find(tree, name);
        }
        return {};
    }

    [[nodiscard]] haylen::navigation3d::Crowd3DClient findCrowd(std::uint64_t tree, std::string_view name) override {
        calls.emplace_back("findCrowd");
        if (answers.findCrowd) {
            return answers.findCrowd(tree, name);
        }
        return {};
    }

    [[nodiscard]] haylen::math::DVec3 getOrigin(std::uint64_t tree, std::string_view name) override {
        calls.emplace_back("getOrigin");
        if (answers.getOrigin) {
            return answers.getOrigin(tree, name);
        }
        return {};
    }

    [[nodiscard]] haylen::navigation3d::NavMesh3DClient fromInstance(HaylenInstance instance) override {
        calls.emplace_back("fromInstance");
        if (answers.fromInstance) {
            return answers.fromInstance(instance);
        }
        return {};
    }

    [[nodiscard]] haylen::navigation3d::Crowd3DClient crowdFromInstance(HaylenInstance instance) override {
        calls.emplace_back("crowdFromInstance");
        if (answers.crowdFromInstance) {
            return answers.crowdFromInstance(instance);
        }
        return {};
    }

    [[nodiscard]] HaylenInstance getInstance(haylen::navigation3d::NavMesh3DClient mesh) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(mesh);
        }
        return {};
    }

    [[nodiscard]] HaylenInstance getCrowdInstance(haylen::navigation3d::Crowd3DClient crowd) override {
        calls.emplace_back("getCrowdInstance");
        if (answers.getCrowdInstance) {
            return answers.getCrowdInstance(crowd);
        }
        return {};
    }

    [[nodiscard]] haylen::navigation3d::NavMesh3DClient fromBackend(haylen::navigation3d::NavMesh3DClient mesh) override {
        calls.emplace_back("fromBackend");
        if (answers.fromBackend) {
            return answers.fromBackend(mesh);
        }
        return {};
    }

    void setMesh(std::uint64_t tree, std::string_view name, haylen::navigation3d::NavMesh3DClient mesh, const haylen::navigation3d::Crowd3DClient::Options& options, haylen::math::DVec3 origin) override {
        calls.emplace_back("setMesh");
        if (answers.setMesh) {
            answers.setMesh(tree, name, mesh, options, origin);
        }
    }
};

} // namespace haylen::test
