// The command "haylen engine contract" generates this file from `engine/contract/navigation3d.json`, and the digest of the rest of the file is `b1c3c39b6c07d393a67ce14c99129e269834cf25829a11c36410ce5881db5ec2`.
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
};

} // namespace haylen::test
