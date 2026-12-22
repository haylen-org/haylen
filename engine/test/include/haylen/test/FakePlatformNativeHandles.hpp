// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `2f34b04d596f74ad934be424e771bc5e48e7dc534f807f3c77c791bcaf1919ae`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/NativeHandlesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.NativeHandles`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformNativeHandles final : public haylen::platform::NativeHandlesProvider {
  public:
    struct Answers {
        std::function<haylen::platform::NativeHandlesClient::Handles()> get;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::platform::NativeHandlesClient::Handles get() noexcept override {
        calls.emplace_back("get");
        if (answers.get) {
            return answers.get();
        }
        return {};
    }
};

} // namespace haylen::test
