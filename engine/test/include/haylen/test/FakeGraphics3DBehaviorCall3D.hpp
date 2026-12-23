// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `10cbf6d2e214da0d43f4f639271ce4743525d5a3446998c682a69defeb45c35b`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/BehaviorCall3DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.graphics3d.BehaviorCall3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphics3DBehaviorCall3D final : public haylen::graphics3d::BehaviorCall3DProvider {
  public:
    struct Answers {
        std::function<haylen::graphics3d::BehaviorCall3DClient::Value(std::uint32_t input)> getInput;
        std::function<void(std::uint32_t output, const haylen::graphics3d::BehaviorCall3DClient::Value& value)> setOutput;
        std::function<void(std::uint32_t flow)> follow;
        std::function<void(std::uint32_t step)> resume;
        std::function<bool(std::uint32_t flow, double seconds)> delay;
        std::function<void()> cancelDelays;
        std::function<std::int64_t(std::uint32_t index)> getState;
        std::function<void(std::uint32_t index, std::int64_t value)> setState;
        std::function<haylen::graphics3d::BehaviorCall3DClient::Value(std::string_view pointer)> getProperty;
        std::function<void(std::string_view pointer, const haylen::graphics3d::BehaviorCall3DClient::Value& value)> setProperty;
        std::function<double()> getTime;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::graphics3d::BehaviorCall3DClient::Value getInput(std::uint32_t input) override {
        calls.emplace_back("getInput");
        if (answers.getInput) {
            return answers.getInput(input);
        }
        return {};
    }

    void setOutput(std::uint32_t output, const haylen::graphics3d::BehaviorCall3DClient::Value& value) override {
        calls.emplace_back("setOutput");
        if (answers.setOutput) {
            answers.setOutput(output, value);
        }
    }

    void follow(std::uint32_t flow) override {
        calls.emplace_back("follow");
        if (answers.follow) {
            answers.follow(flow);
        }
    }

    void resume(std::uint32_t step) override {
        calls.emplace_back("resume");
        if (answers.resume) {
            answers.resume(step);
        }
    }

    [[nodiscard]] bool delay(std::uint32_t flow, double seconds) override {
        calls.emplace_back("delay");
        if (answers.delay) {
            return answers.delay(flow, seconds);
        }
        return {};
    }

    void cancelDelays() noexcept override {
        calls.emplace_back("cancelDelays");
        if (answers.cancelDelays) {
            answers.cancelDelays();
        }
    }

    [[nodiscard]] std::int64_t getState(std::uint32_t index) override {
        calls.emplace_back("getState");
        if (answers.getState) {
            return answers.getState(index);
        }
        return {};
    }

    void setState(std::uint32_t index, std::int64_t value) override {
        calls.emplace_back("setState");
        if (answers.setState) {
            answers.setState(index, value);
        }
    }

    [[nodiscard]] haylen::graphics3d::BehaviorCall3DClient::Value getProperty(std::string_view pointer) override {
        calls.emplace_back("getProperty");
        if (answers.getProperty) {
            return answers.getProperty(pointer);
        }
        return {};
    }

    void setProperty(std::string_view pointer, const haylen::graphics3d::BehaviorCall3DClient::Value& value) override {
        calls.emplace_back("setProperty");
        if (answers.setProperty) {
            answers.setProperty(pointer, value);
        }
    }

    [[nodiscard]] double getTime() noexcept override {
        calls.emplace_back("getTime");
        if (answers.getTime) {
            return answers.getTime();
        }
        return {};
    }
};

} // namespace haylen::test
