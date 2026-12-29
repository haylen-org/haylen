// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `afb775b1c8da2aeef25a60a529f7c04b0c16f2ab7d7fadb6821d55c9c7d0eb7b`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/GamepadsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.Gamepads`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformGamepads final : public haylen::platform::GamepadsProvider {
  public:
    struct Answers {
        std::function<haylen::platform::GamepadsClient::Pads()> poll;
        std::function<void(std::span<const bool> sensors)> setMotion;
        std::function<void(std::uint32_t slot, const haylen::platform::Rumble& rumble)> rumble;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::platform::GamepadsClient::Pads poll() noexcept override {
        calls.emplace_back("poll");
        if (answers.poll) {
            return answers.poll();
        }
        return {};
    }

    void setMotion(std::span<const bool> sensors) noexcept override {
        calls.emplace_back("setMotion");
        if (answers.setMotion) {
            answers.setMotion(sensors);
        }
    }

    void rumble(std::uint32_t slot, const haylen::platform::Rumble& rumble) override {
        calls.emplace_back("rumble");
        if (answers.rumble) {
            answers.rumble(slot, rumble);
        }
    }
};

} // namespace haylen::test
