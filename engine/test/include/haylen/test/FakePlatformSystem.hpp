// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `b7ca46e1a3dcfabeb570b98ebad4ebb2552a69ea2c2a5be50ab94394a51dcf48`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/SystemProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.System`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformSystem final : public haylen::platform::SystemProvider {
  public:
    struct Answers {
        std::function<std::string_view()> getName;
        std::function<haylen::platform::SystemClient::Info()> getInfo;
        std::function<bool()> hasPointerDevice;
        std::function<bool()> hasKeyRepeats;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::string_view getName() noexcept override {
        calls.emplace_back("getName");
        if (answers.getName) {
            return answers.getName();
        }
        return {};
    }

    [[nodiscard]] haylen::platform::SystemClient::Info getInfo() override {
        calls.emplace_back("getInfo");
        if (answers.getInfo) {
            return answers.getInfo();
        }
        return {};
    }

    [[nodiscard]] bool hasPointerDevice() noexcept override {
        calls.emplace_back("hasPointerDevice");
        if (answers.hasPointerDevice) {
            return answers.hasPointerDevice();
        }
        return {};
    }

    [[nodiscard]] bool hasKeyRepeats() noexcept override {
        calls.emplace_back("hasKeyRepeats");
        if (answers.hasKeyRepeats) {
            return answers.hasKeyRepeats();
        }
        return {};
    }
};

} // namespace haylen::test
