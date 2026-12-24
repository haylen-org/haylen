// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `07195d472f037c3ced278e13a20e29636d129554dd15a3aff6fe117adb5fe56c`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/xr/SessionsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.xr.Sessions`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeXrSessions final : public haylen::xr::SessionsProvider {
  public:
    struct Answers {
        std::function<void(haylen::xr::RuntimeClient::Mode mode, HaylenOwner owner, HaylenCallback answered)> getSupport;
        std::function<void(const haylen::xr::SessionsClient::Options& options, HaylenOwner owner, HaylenCallback opened)> open;
        std::function<void(HaylenSink sessions)> list;
        std::function<haylen::xr::SessionsClient::Info(HaylenHandle session)> getInfo;
        std::function<haylen::xr::SessionClient::Frame(HaylenHandle session)> getFrame;
        std::function<haylen::xr::SessionClient::View(HaylenHandle session, std::uint32_t index)> getView;
        std::function<haylen::xr::SessionClient::Location(HaylenHandle session, haylen::xr::SessionClient::Space space)> locate;
        std::function<void(HaylenHandle session)> close;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void getSupport(haylen::xr::RuntimeClient::Mode mode, HaylenOwner owner, HaylenCallback answered) override {
        calls.emplace_back("getSupport");
        if (answers.getSupport) {
            answers.getSupport(mode, owner, answered);
            return;
        }
        haylen::core::ContractCallback(answered).release();
    }

    void open(const haylen::xr::SessionsClient::Options& options, HaylenOwner owner, HaylenCallback opened) override {
        calls.emplace_back("open");
        if (answers.open) {
            answers.open(options, owner, opened);
            return;
        }
        haylen::core::ContractCallback(opened).release();
    }

    void list(HaylenSink sessions) noexcept override {
        calls.emplace_back("list");
        if (answers.list) {
            answers.list(sessions);
        }
    }

    [[nodiscard]] haylen::xr::SessionsClient::Info getInfo(HaylenHandle session) override {
        calls.emplace_back("getInfo");
        if (answers.getInfo) {
            return answers.getInfo(session);
        }
        return {};
    }

    [[nodiscard]] haylen::xr::SessionClient::Frame getFrame(HaylenHandle session) override {
        calls.emplace_back("getFrame");
        if (answers.getFrame) {
            return answers.getFrame(session);
        }
        return {};
    }

    [[nodiscard]] haylen::xr::SessionClient::View getView(HaylenHandle session, std::uint32_t index) override {
        calls.emplace_back("getView");
        if (answers.getView) {
            return answers.getView(session, index);
        }
        return {};
    }

    [[nodiscard]] haylen::xr::SessionClient::Location locate(HaylenHandle session, haylen::xr::SessionClient::Space space) override {
        calls.emplace_back("locate");
        if (answers.locate) {
            return answers.locate(session, space);
        }
        return {};
    }

    void close(HaylenHandle session) override {
        calls.emplace_back("close");
        if (answers.close) {
            answers.close(session);
        }
    }
};

} // namespace haylen::test
