// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `7cab0571ecb82a792451f00052dbfc2a45e9313f80a01f877ee09a0aa507b454`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/AccessibilityProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.Accessibility`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformAccessibility final : public haylen::platform::AccessibilityProvider {
  public:
    struct Answers {
        std::function<bool(std::uint32_t output)> isWanted;
        std::function<void(const haylen::platform::AccessibilityClient::Update& update)> update;
        std::function<void(std::string_view text, haylen::platform::AccessibilityClient::Live live)> announce;
        std::function<void(const haylen::platform::AccessibilityClient::OutputMirror& mirror)> setOutputMirror;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] bool isWanted(std::uint32_t output) noexcept override {
        calls.emplace_back("isWanted");
        if (answers.isWanted) {
            return answers.isWanted(output);
        }
        return {};
    }

    void update(const haylen::platform::AccessibilityClient::Update& update) override {
        calls.emplace_back("update");
        if (answers.update) {
            answers.update(update);
        }
    }

    void announce(std::string_view text, haylen::platform::AccessibilityClient::Live live) noexcept override {
        calls.emplace_back("announce");
        if (answers.announce) {
            answers.announce(text, live);
        }
    }

    void setOutputMirror(const haylen::platform::AccessibilityClient::OutputMirror& mirror) override {
        calls.emplace_back("setOutputMirror");
        if (answers.setOutputMirror) {
            answers.setOutputMirror(mirror);
        }
    }
};

} // namespace haylen::test
