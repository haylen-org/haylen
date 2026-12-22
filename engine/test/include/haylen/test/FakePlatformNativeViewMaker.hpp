// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `7cc8f9a230ce604257e820b550f2ab30ac9dd1eab14c068752f8972423141916`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/NativeViewMakerProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.platform.NativeViewMaker`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformNativeViewMaker final : public haylen::platform::NativeViewMakerProvider {
  public:
    struct Answers {
        std::function<haylen::platform::NativeViewContentClient(const haylen::platform::NativeViewMakerClient::Request& request, HaylenCallback events)> make;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::platform::NativeViewContentClient make(const haylen::platform::NativeViewMakerClient::Request& request, HaylenCallback events) override {
        calls.emplace_back("make");
        if (answers.make) {
            return answers.make(request, events);
        }
        haylen::core::ContractCallback(events).release();
        return {};
    }
};

} // namespace haylen::test
