// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `f2664a8960ed23335428904ebe57341ab1be5aa7034620538cb1209861205004`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/NativeViewsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.NativeViews`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformNativeViews final : public haylen::platform::NativeViewsProvider {
  public:
    struct Answers {
        std::function<haylen::platform::NativeViewsClient::Stacking()> getStacking;
        std::function<haylen::platform::NativeOverlayClient(std::uint32_t output)> openOverlay;
        std::function<haylen::platform::NativeViewClient(HaylenCallback events, const haylen::platform::NativeViewsClient::Options& options)> create;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::platform::NativeViewsClient::Stacking getStacking() noexcept override {
        calls.emplace_back("getStacking");
        if (answers.getStacking) {
            return answers.getStacking();
        }
        return {};
    }

    [[nodiscard]] haylen::platform::NativeOverlayClient openOverlay(std::uint32_t output) override {
        calls.emplace_back("openOverlay");
        if (answers.openOverlay) {
            return answers.openOverlay(output);
        }
        return {};
    }

    [[nodiscard]] haylen::platform::NativeViewClient create(HaylenCallback events, const haylen::platform::NativeViewsClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(events, options);
        }
        haylen::core::ContractCallback(events).release();
        return {};
    }
};

} // namespace haylen::test
