// The command "haylen engine contract" generates this file from `engine/contract/navigation3d.json`, and the digest of the rest of the file is `2d568c1c4af34dce85e82542c14bfd52bcf5bec957fe9015ca76f87c8fce8c4e`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/navigation/Agents3DProvider.hpp"
#include "haylen/core/ContractCallback.hpp"

namespace haylen::test {

// A fake of the service `haylen.navigation3d.Agents3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNavigation3DAgents3D final : public haylen::navigation3d::Agents3DProvider {
  public:
    struct Answers {
        std::function<bool(std::uint64_t tree, std::uint64_t node, haylen::math::Vec3 point)> walkTo;
        std::function<void(std::uint64_t tree, std::uint64_t node, haylen::math::Vec3 velocity)> steer;
        std::function<void(std::uint64_t tree, std::uint64_t node)> stop;
        std::function<bool(std::uint64_t tree, std::uint64_t node)> completeLink;
        std::function<haylen::navigation3d::Agents3DClient::Facts(std::uint64_t tree, std::uint64_t node)> getFacts;
        std::function<void(std::uint64_t tree, std::uint64_t node, const haylen::navigation3d::AreaCosts3D& filter)> setFilter;
        std::function<haylen::navigation3d::AreaCosts3D(std::uint64_t tree, std::uint64_t node)> getFilter;
        std::function<void(std::uint64_t tree, std::uint64_t node, haylen::navigation3d::Agents3DClient::Event event, HaylenCallback heard, HaylenOwner owner)> listen;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] bool walkTo(std::uint64_t tree, std::uint64_t node, haylen::math::Vec3 point) override {
        calls.emplace_back("walkTo");
        if (answers.walkTo) {
            return answers.walkTo(tree, node, point);
        }
        return {};
    }

    void steer(std::uint64_t tree, std::uint64_t node, haylen::math::Vec3 velocity) override {
        calls.emplace_back("steer");
        if (answers.steer) {
            answers.steer(tree, node, velocity);
        }
    }

    void stop(std::uint64_t tree, std::uint64_t node) override {
        calls.emplace_back("stop");
        if (answers.stop) {
            answers.stop(tree, node);
        }
    }

    [[nodiscard]] bool completeLink(std::uint64_t tree, std::uint64_t node) override {
        calls.emplace_back("completeLink");
        if (answers.completeLink) {
            return answers.completeLink(tree, node);
        }
        return {};
    }

    [[nodiscard]] haylen::navigation3d::Agents3DClient::Facts getFacts(std::uint64_t tree, std::uint64_t node) override {
        calls.emplace_back("getFacts");
        if (answers.getFacts) {
            return answers.getFacts(tree, node);
        }
        return {};
    }

    void setFilter(std::uint64_t tree, std::uint64_t node, const haylen::navigation3d::AreaCosts3D& filter) override {
        calls.emplace_back("setFilter");
        if (answers.setFilter) {
            answers.setFilter(tree, node, filter);
        }
    }

    [[nodiscard]] haylen::navigation3d::AreaCosts3D getFilter(std::uint64_t tree, std::uint64_t node) override {
        calls.emplace_back("getFilter");
        if (answers.getFilter) {
            return answers.getFilter(tree, node);
        }
        return {};
    }

    void listen(std::uint64_t tree, std::uint64_t node, haylen::navigation3d::Agents3DClient::Event event, HaylenCallback heard, HaylenOwner owner) override {
        calls.emplace_back("listen");
        if (answers.listen) {
            answers.listen(tree, node, event, heard, owner);
            return;
        }
        haylen::core::ContractCallback(heard).release();
    }
};

} // namespace haylen::test
