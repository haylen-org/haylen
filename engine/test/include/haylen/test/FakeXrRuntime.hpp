// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `3cdbc1341890a419329e20c6f79ef4920951b68e254ffa5655f513880d8f7df2`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/xr/RuntimeProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.xr.Runtime`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeXrRuntime final : public haylen::xr::RuntimeProvider {
  public:
    struct Answers {
        std::function<std::string_view()> getName;
        std::function<void(haylen::xr::RuntimeClient::Mode mode, HaylenCallback done)> getSupport;
        std::function<haylen::xr::SessionClient(const haylen::xr::RuntimeClient::Request& request, HaylenCallback events, haylen::xr::TrackingClient tracking)> open;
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

    void getSupport(haylen::xr::RuntimeClient::Mode mode, HaylenCallback done) override {
        calls.emplace_back("getSupport");
        if (answers.getSupport) {
            answers.getSupport(mode, done);
            return;
        }
        haylen::core::ContractCallback(done).release();
    }

    [[nodiscard]] haylen::xr::SessionClient open(const haylen::xr::RuntimeClient::Request& request, HaylenCallback events, haylen::xr::TrackingClient tracking) override {
        calls.emplace_back("open");
        if (answers.open) {
            return answers.open(request, events, tracking);
        }
        haylen::core::ContractCallback(events).release();
        return {};
    }
};

} // namespace haylen::test
