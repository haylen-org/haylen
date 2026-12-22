// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `7e41d64650a5b6c53fe02435da29868660c34e7efe7bd05e5ef78b7904ff19e0`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/xr/ExtensionProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.xr.Extension`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeXrExtension final : public haylen::xr::ExtensionProvider {
  public:
    struct Answers {
        std::function<std::string_view()> getName;
        std::function<void(std::string_view runtime, haylen::xr::RuntimeClient::Mode mode, HaylenSink features)> listFeatures;
        std::function<void(haylen::xr::SessionClient session, haylen::xr::TrackingClient tracking)> start;
        std::function<void(haylen::xr::SessionClient session, const haylen::xr::SessionClient::Frame& frame)> update;
        std::function<void(haylen::xr::SessionClient session)> stop;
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

    void listFeatures(std::string_view runtime, haylen::xr::RuntimeClient::Mode mode, HaylenSink features) noexcept override {
        calls.emplace_back("listFeatures");
        if (answers.listFeatures) {
            answers.listFeatures(runtime, mode, features);
        }
    }

    void start(haylen::xr::SessionClient session, haylen::xr::TrackingClient tracking) override {
        calls.emplace_back("start");
        if (answers.start) {
            answers.start(session, tracking);
        }
    }

    void update(haylen::xr::SessionClient session, const haylen::xr::SessionClient::Frame& frame) override {
        calls.emplace_back("update");
        if (answers.update) {
            answers.update(session, frame);
        }
    }

    void stop(haylen::xr::SessionClient session) noexcept override {
        calls.emplace_back("stop");
        if (answers.stop) {
            answers.stop(session);
        }
    }
};

} // namespace haylen::test
