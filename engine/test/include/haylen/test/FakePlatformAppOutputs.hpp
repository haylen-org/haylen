// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `bb2cb0a3a164c09a8ec88207c2389b0e23991910eca7123f9b52db4e7e7ee4e8`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/AppOutputsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.AppOutputs`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformAppOutputs final : public haylen::platform::AppOutputsProvider {
  public:
    struct Answers {
        std::function<std::uint32_t(std::string_view display, const haylen::platform::OutputsClient::Options& options, HaylenOwner owner)> open;
        std::function<void(HaylenSink outputs)> listOutputs;
        std::function<haylen::platform::AppOutputsClient::Description(std::uint32_t output)> describe;
        std::function<HaylenHandle(std::uint32_t output, HaylenOwner owner)> getTarget;
        std::function<void(std::uint32_t output)> close;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::uint32_t open(std::string_view display, const haylen::platform::OutputsClient::Options& options, HaylenOwner owner) override {
        calls.emplace_back("open");
        if (answers.open) {
            return answers.open(display, options, owner);
        }
        return {};
    }

    void listOutputs(HaylenSink outputs) noexcept override {
        calls.emplace_back("listOutputs");
        if (answers.listOutputs) {
            answers.listOutputs(outputs);
        }
    }

    [[nodiscard]] haylen::platform::AppOutputsClient::Description describe(std::uint32_t output) override {
        calls.emplace_back("describe");
        if (answers.describe) {
            return answers.describe(output);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle getTarget(std::uint32_t output, HaylenOwner owner) override {
        calls.emplace_back("getTarget");
        if (answers.getTarget) {
            return answers.getTarget(output, owner);
        }
        return {};
    }

    void close(std::uint32_t output) override {
        calls.emplace_back("close");
        if (answers.close) {
            answers.close(output);
        }
    }
};

} // namespace haylen::test
