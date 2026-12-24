// The command "haylen engine contract" generates this file from `engine/contract/navigation2d.json`, and the digest of the rest of the file is `0a903e5c8e93720a2a5901d19d17baf0a599b79213fe4eab146656f93ad28732`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/navigation/Crowd2DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.navigation2d.Crowd2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNavigation2DCrowd2D final : public haylen::navigation2d::Crowd2DProvider {
  public:
    struct Answers {
        std::function<std::uint32_t(const haylen::navigation2d::AreaCosts2D& filter)> addFilter;
        std::function<void(std::uint32_t index, const haylen::navigation2d::AreaCosts2D& filter)> setFilter;
        std::function<std::uint32_t(const haylen::navigation2d::Crowd2DClient::Agent& agent)> addAgent;
        std::function<void(std::uint32_t agent, const haylen::navigation2d::Crowd2DClient::Agent& values)> setAgent;
        std::function<bool(std::uint32_t agent)> removeAgent;
        std::function<bool(std::uint32_t agent)> hasAgent;
        std::function<void(HaylenSink agents)> readAgents;
        std::function<bool(std::uint32_t agent, haylen::math::Vec2 target)> setTarget;
        std::function<void(std::uint32_t agent, haylen::math::Vec2 velocity)> setVelocity;
        std::function<void(std::uint32_t agent)> clearTarget;
        std::function<bool(std::uint32_t agent, haylen::math::Vec2 position)> setPosition;
        std::function<bool(std::uint32_t agent)> completeLink;
        std::function<void(float deltaSeconds)> step;
        std::function<haylen::navigation2d::Crowd2DClient::AgentFacts(std::uint32_t agent)> getAgent;
        std::function<void(HaylenSink entries)> readLinkEntries;
        std::function<void(haylen::debug::DebugDrawClient target)> drawDebug;
        std::function<void()> release;
    };

    FakeNavigation2DCrowd2D() : Crowd2DProvider(this) {}

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::uint32_t addFilter(const haylen::navigation2d::AreaCosts2D& filter) override {
        calls.emplace_back("addFilter");
        if (answers.addFilter) {
            return answers.addFilter(filter);
        }
        return {};
    }

    void setFilter(std::uint32_t index, const haylen::navigation2d::AreaCosts2D& filter) override {
        calls.emplace_back("setFilter");
        if (answers.setFilter) {
            answers.setFilter(index, filter);
        }
    }

    [[nodiscard]] std::uint32_t addAgent(const haylen::navigation2d::Crowd2DClient::Agent& agent) override {
        calls.emplace_back("addAgent");
        if (answers.addAgent) {
            return answers.addAgent(agent);
        }
        return {};
    }

    void setAgent(std::uint32_t agent, const haylen::navigation2d::Crowd2DClient::Agent& values) override {
        calls.emplace_back("setAgent");
        if (answers.setAgent) {
            answers.setAgent(agent, values);
        }
    }

    [[nodiscard]] bool removeAgent(std::uint32_t agent) override {
        calls.emplace_back("removeAgent");
        if (answers.removeAgent) {
            return answers.removeAgent(agent);
        }
        return {};
    }

    [[nodiscard]] bool hasAgent(std::uint32_t agent) noexcept override {
        calls.emplace_back("hasAgent");
        if (answers.hasAgent) {
            return answers.hasAgent(agent);
        }
        return {};
    }

    void readAgents(HaylenSink agents) noexcept override {
        calls.emplace_back("readAgents");
        if (answers.readAgents) {
            answers.readAgents(agents);
        }
    }

    [[nodiscard]] bool setTarget(std::uint32_t agent, haylen::math::Vec2 target) override {
        calls.emplace_back("setTarget");
        if (answers.setTarget) {
            return answers.setTarget(agent, target);
        }
        return {};
    }

    void setVelocity(std::uint32_t agent, haylen::math::Vec2 velocity) override {
        calls.emplace_back("setVelocity");
        if (answers.setVelocity) {
            answers.setVelocity(agent, velocity);
        }
    }

    void clearTarget(std::uint32_t agent) override {
        calls.emplace_back("clearTarget");
        if (answers.clearTarget) {
            answers.clearTarget(agent);
        }
    }

    [[nodiscard]] bool setPosition(std::uint32_t agent, haylen::math::Vec2 position) override {
        calls.emplace_back("setPosition");
        if (answers.setPosition) {
            return answers.setPosition(agent, position);
        }
        return {};
    }

    [[nodiscard]] bool completeLink(std::uint32_t agent) override {
        calls.emplace_back("completeLink");
        if (answers.completeLink) {
            return answers.completeLink(agent);
        }
        return haylen::navigation2d::Crowd2DProvider::completeLink(agent);
    }

    void step(float deltaSeconds) override {
        calls.emplace_back("step");
        if (answers.step) {
            answers.step(deltaSeconds);
        }
    }

    [[nodiscard]] haylen::navigation2d::Crowd2DClient::AgentFacts getAgent(std::uint32_t agent) override {
        calls.emplace_back("getAgent");
        if (answers.getAgent) {
            return answers.getAgent(agent);
        }
        return {};
    }

    void readLinkEntries(HaylenSink entries) noexcept override {
        calls.emplace_back("readLinkEntries");
        if (answers.readLinkEntries) {
            answers.readLinkEntries(entries);
            return;
        }
        haylen::navigation2d::Crowd2DProvider::readLinkEntries(entries);
    }

    void drawDebug(haylen::debug::DebugDrawClient target) override {
        calls.emplace_back("drawDebug");
        if (answers.drawDebug) {
            answers.drawDebug(target);
            return;
        }
        haylen::navigation2d::Crowd2DProvider::drawDebug(target);
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
