// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `7ebbf07de240e3e2dd3177ad6429321ebef128e7871a395cd9b9f813bdf4c08f`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/xr/SystemRuntimeProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.xr.SystemRuntime`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeXrSystemRuntime final : public haylen::xr::SystemRuntimeProvider {
  public:
    struct Answers {
        std::function<haylen::xr::RuntimeClient()> getRuntime;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::xr::RuntimeClient getRuntime() noexcept override {
        calls.emplace_back("getRuntime");
        if (answers.getRuntime) {
            return answers.getRuntime();
        }
        return {};
    }
};

} // namespace haylen::test
