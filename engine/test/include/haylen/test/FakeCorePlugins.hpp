// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `d86f3ebee3a66efa04ebf11a245eb36c7e4a41698837a5881a54065b2f7fd8d7`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/PluginsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.core.Plugins`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeCorePlugins final : public haylen::core::PluginsProvider {
  public:
    struct Answers {
        std::function<std::uint32_t()> getCount;
        std::function<haylen::core::PluginsClient::Info(std::uint32_t index)> describe;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::uint32_t getCount() noexcept override {
        calls.emplace_back("getCount");
        if (answers.getCount) {
            return answers.getCount();
        }
        return {};
    }

    [[nodiscard]] haylen::core::PluginsClient::Info describe(std::uint32_t index) override {
        calls.emplace_back("describe");
        if (answers.describe) {
            return answers.describe(index);
        }
        return {};
    }
};

} // namespace haylen::test
