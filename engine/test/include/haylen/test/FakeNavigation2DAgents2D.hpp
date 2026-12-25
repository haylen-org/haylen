// The command "haylen engine contract" generates this file from `engine/contract/navigation2d.json`, and the digest of the rest of the file is `db9e174eb4e1970e23047483bf72b3d812c8ebf2f8d3b63ae53a2b450564bcef`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/navigation/Agents2DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.navigation2d.Agents2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNavigation2DAgents2D final : public haylen::navigation2d::Agents2DProvider {
  public:
    struct Answers {
        std::function<bool(std::uint64_t tree, std::uint64_t node, haylen::math::Vec2 point)> walkTo;
        std::function<void(std::uint64_t tree, std::uint64_t node, haylen::math::Vec2 velocity)> steer;
        std::function<void(std::uint64_t tree, std::uint64_t node)> stop;
        std::function<bool(std::uint64_t tree, std::uint64_t node)> completeLink;
        std::function<haylen::navigation2d::Agents2DClient::Facts(std::uint64_t tree, std::uint64_t node)> getFacts;
        std::function<void(std::uint64_t tree, std::uint64_t node, const haylen::navigation2d::AreaCosts2D& filter)> setFilter;
        std::function<haylen::navigation2d::AreaCosts2D(std::uint64_t tree, std::uint64_t node)> getFilter;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] bool walkTo(std::uint64_t tree, std::uint64_t node, haylen::math::Vec2 point) override {
        calls.emplace_back("walkTo");
        if (answers.walkTo) {
            return answers.walkTo(tree, node, point);
        }
        return {};
    }

    void steer(std::uint64_t tree, std::uint64_t node, haylen::math::Vec2 velocity) override {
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

    [[nodiscard]] haylen::navigation2d::Agents2DClient::Facts getFacts(std::uint64_t tree, std::uint64_t node) override {
        calls.emplace_back("getFacts");
        if (answers.getFacts) {
            return answers.getFacts(tree, node);
        }
        return {};
    }

    void setFilter(std::uint64_t tree, std::uint64_t node, const haylen::navigation2d::AreaCosts2D& filter) override {
        calls.emplace_back("setFilter");
        if (answers.setFilter) {
            answers.setFilter(tree, node, filter);
        }
    }

    [[nodiscard]] haylen::navigation2d::AreaCosts2D getFilter(std::uint64_t tree, std::uint64_t node) override {
        calls.emplace_back("getFilter");
        if (answers.getFilter) {
            return answers.getFilter(tree, node);
        }
        return {};
    }
};

} // namespace haylen::test
